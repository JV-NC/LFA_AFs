/* ═══════════════════════════════════════════════════════════════════
 *  lfa_core — CLI JSON para a GUI (LFA Studio).
 *
 *  Contrato de uso:
 *    lfa_core <flag> -i <in.json> [-o <out.json>]
 *    lfa_core --testar-palavra <palavra> -i <in.json>
 *    lfa_core --testar-lote <lote.txt>  -i <in.json> -o <relatorio.txt>
 *    lfa_core --validar -i <in.json>
 *
 *  -k <chave> escolhe o autômato do arquivo (ex.: automato2) nas operações
 *  unárias e nos testes; sem -k usa o primeiro.
 *
 *  Flags suportadas:
 *    --remover-mult-iniciais   AFN com múltiplos iniciais → AFN-λ
 *    --remover-lambda          AFN-λ → AFN
 *    --determinizar            AFN → AFD
 *    --minimizar               Minimiza AFD
 *    --complemento             Complemento de AFD
 *    --uniao                   A ∪ B  (dois autômatos no mesmo JSON)
 *    --intersecao              A ∩ B
 *    --subtracao               A − B
 *    --validar                 só confere o JSON (OK ou motivo do erro)
 *    --testar-palavra <w>      imprime ACEITA ou REJEITADA no stdout
 *    --testar-lote <lote.txt>  grava relatório texto em -o
 *
 *  Saída: 0 em sucesso, não-zero em erro (mensagens em stderr).
 * ═══════════════════════════════════════════════════════════════════ */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#endif

#include "af.h"
#include "af_json.h"
#include "conversions.h"
#include "operations.h"
#include "simulator.h"

/* ── utilitários ──────────────────────────────────────────────────── */

static const char *arg_value(int argc, char **argv, const char *flag) {
    for (int i = 1; i < argc - 1; i++) {
        if (strcmp(argv[i], flag) == 0) return argv[i + 1];
    }
    return NULL;
}

/* Se o snprintf cortou o texto no meio de uma letra UTF-8 (ex.: "é"), remove o pedaço */
static void utf8_trim(char *s) {
    size_t n = strlen(s), i = n;
    while (i > 0 && ((unsigned char)s[i - 1] & 0xC0) == 0x80) i--;   /* bytes de continuação */
    if (i == 0) return;
    unsigned char lead = (unsigned char)s[i - 1];
    size_t need = lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : lead >= 0xC0 ? 2 : 1;
    if (n - (i - 1) < need) s[i - 1] = '\0';
}

static int save_single(AF *af, const char *name, const char *out_path) {
    AF *afs[1] = { af };
    const char *names[1] = { name ? name : "resultado" };
    int rc = af_save_json(afs, names, 1, out_path);
    return rc;
}

static void free_many(AF **afs, char **names, int count) {
    if (!afs) return;
    for (int i = 0; i < count; i++) {
        if (afs[i])   af_free(afs[i]);
        if (names && names[i]) free(names[i]);
    }
    free(afs);
    free(names);
}

static const char *type_name(AFType t) {
    return t == AF_TYPE_AFD ? "AFD" : t == AF_TYPE_AFN ? "AFN" : "AFN-λ";
}

/* Autômato escolhido com -k (ex.: "automato2"); sem -k usa o primeiro */
static const char *g_key = NULL;

/* Carrega o arquivo e devolve em *idx a posição do autômato escolhido */
static AF **load_selected(const char *in_path, char ***names, int *count, int *idx) {
    char **keys = NULL;
    AF **afs = af_load_json_keys(in_path, names, &keys, count);
    *idx = 0;
    if (!afs) return NULL;

    int found = g_key ? -1 : 0;
    for (int i = 0; g_key && i < *count; i++) {
        if (strcmp(keys[i], g_key) == 0) found = i;
    }
    if (found < 0) {
        fprintf(stderr, "[erro] o arquivo não tem o autômato \"%s\".\n", g_key);
    }
    for (int i = 0; i < *count; i++) free(keys[i]);
    free(keys);
    if (found < 0) {
        free_many(afs, *names, *count);
        *names = NULL;
        *count = 0;
        return NULL;
    }
    *idx = found;
    return afs;
}

/* Operações unárias: carrega 1 AF, aplica função, salva. */
static int run_unary(const char *in_path, const char *out_path,
                     AF *(*fn)(const AF *), const char *op_label) {
    char **names = NULL;
    int count = 0, idx = 0;
    AF **afs = load_selected(in_path, &names, &count, &idx);
    if (!afs || count < 1) {
        fprintf(stderr, "[lfa_core] Falha ao carregar '%s'.\n", in_path);
        free_many(afs, names, count);
        return 2;
    }

    const AF *in = afs[idx];
    const char *chave = g_key ? g_key : "automato1";
    AF *out = NULL;

    /* Casos em que não há nada a fazer: mantém o autômato igual e avisa */
    if (fn == afn_multi_to_afn_lambda && in->initial_states->count <= 1) {
        printf("AVISO: %s já possui apenas um estado inicial; nada a fazer, o autômato foi mantido igual.\n", chave);
        out = af_clone(in);
    } else if (fn == afn_lambda_to_afn && in->type != AF_TYPE_AFN_LAMBDA) {
        printf("AVISO: %s não tem transições λ; nada a remover, o autômato foi mantido igual.\n", chave);
        out = af_clone(in);
    } else if ((fn == afd_minimize || fn == af_complement) && in->type != AF_TYPE_AFD) {
        fprintf(stderr, "[erro] %s exige um AFD, mas %s é %s. Use \"3. Determinizar\" antes e aplique a operação no resultado.\n",
                fn == afd_minimize ? "Minimizar" : "O complemento", chave, type_name(in->type));
        free_many(afs, names, count);
        return 3;
    } else {
        out = fn(in);
    }
    if (!out) {
        fprintf(stderr, "[lfa_core] Operação '%s' retornou erro.\n", op_label);
        free_many(afs, names, count);
        return 3;
    }

    char result_name[512];
    snprintf(result_name, sizeof(result_name), "%s(%s)", op_label, names[idx]);
    utf8_trim(result_name);
    int rc = save_single(out, result_name, out_path);
    if (rc != 0) {
        fprintf(stderr, "[lfa_core] Falha ao gravar '%s'.\n", out_path);
    } else {
        printf("OK: %s gerado em %s\n", op_label, out_path);
    }

    af_free(out);
    free_many(afs, names, count);
    return rc == 0 ? 0 : 4;
}

/* Operações binárias: usa automato1 e automato2 do mesmo JSON. */
static int run_binary(const char *in_path, const char *out_path,
                      AF *(*fn)(const AF *, const AF *), const char *op_label) {
    char **names = NULL, **keys = NULL;
    int count = 0;
    AF **afs = af_load_json_keys(in_path, &names, &keys, &count);
    if (!afs) return 2;

    /* A = "automato1" e B = "automato2" pelo nome (se faltar, usa a ordem do arquivo) */
    int ia = 0, ib = 1;
    for (int i = 0; i < count; i++) {
        if (strcmp(keys[i], "automato1") == 0) ia = i;
        if (strcmp(keys[i], "automato2") == 0) ib = i;
    }
    for (int i = 0; i < count; i++) free(keys[i]);
    free(keys);
    if (ia == ib) ib = (ia == 0) ? 1 : 0;

    if (count < 2) {
        const char *nome = fn == af_union ? "A união" : fn == af_intersection ? "A interseção" : "A subtração";
        fprintf(stderr, "[erro] %s precisa de dois autômatos no arquivo (automato1 e automato2), mas ele tem só %d.\n",
                nome, count);
        free_many(afs, names, count);
        return 2;
    }

    /* O produto exige AFDs: AFN/AFN-λ é determinizado antes (a linguagem não muda) */
    AF *det[2] = { NULL, NULL };
    const AF *op[2] = { afs[ia], afs[ib] };
    for (int i = 0; i < 2; i++) {
        if (op[i]->type != AF_TYPE_AFD) {
            printf("AVISO: automato%d é %s; ele foi determinizado automaticamente antes da operação.\n",
                   i + 1, type_name(op[i]->type));
            det[i] = afn_to_afd(op[i]);
            op[i] = det[i];
        }
    }

    AF *out = fn(op[0], op[1]);
    for (int i = 0; i < 2; i++) if (det[i]) af_free(det[i]);
    if (!out) {
        fprintf(stderr, "[lfa_core] Operação '%s' retornou erro.\n", op_label);
        free_many(afs, names, count);
        return 3;
    }

    char result_name[512];
    snprintf(result_name, sizeof(result_name), "%s(%s, %s)", op_label, names[ia], names[ib]);
    utf8_trim(result_name);
    int rc = save_single(out, result_name, out_path);
    if (rc != 0) {
        fprintf(stderr, "[lfa_core] Falha ao gravar '%s'.\n", out_path);
    } else {
        printf("OK: %s gerado em %s\n", op_label, out_path);
    }

    af_free(out);
    free_many(afs, names, count);
    return rc == 0 ? 0 : 4;
}

/* Teste de palavra única: imprime ACEITA ou REJEITADA. */
static int run_test_word(const char *in_path, const char *word) {
    char **names = NULL;
    int count = 0, idx = 0;
    AF **afs = load_selected(in_path, &names, &count, &idx);
    if (!afs || count < 1) {
        fprintf(stderr, "[lfa_core] Falha ao carregar '%s'.\n", in_path);
        free_many(afs, names, count);
        return 2;
    }

    /* Palavra vazia pode vir como "", "&" ou "lambda" */
    const char *w = word ? word : "";
    if (strcmp(w, "&") == 0 || strcmp(w, "lambda") == 0 || strcmp(w, "λ") == 0) {
        w = "";
    }

    bool ok = simulate_word(afs[idx], w);
    printf("%s\n", ok ? "ACEITA" : "REJEITADA");

    free_many(afs, names, count);
    return 0;
}

/* Teste em lote: lê .txt (uma palavra por linha) e grava relatório. */
static int run_test_batch(const char *in_path, const char *batch_path, const char *out_path) {
    char **names = NULL;
    int count = 0, idx = 0;
    AF **afs = load_selected(in_path, &names, &count, &idx);
    if (!afs || count < 1) {
        fprintf(stderr, "[lfa_core] Falha ao carregar '%s'.\n", in_path);
        free_many(afs, names, count);
        return 2;
    }

    FILE *in = fopen(batch_path, "r");
    if (!in) {
        fprintf(stderr, "[lfa_core] Falha ao abrir lote '%s'.\n", batch_path);
        free_many(afs, names, count);
        return 2;
    }

    FILE *out = out_path ? fopen(out_path, "w") : stdout;
    if (!out) {
        fprintf(stderr, "[lfa_core] Falha ao criar relatório '%s'.\n", out_path);
        fclose(in);
        free_many(afs, names, count);
        return 2;
    }

    fprintf(out, "Relatório de testes — %s\n", names[idx]);
    fprintf(out, "----------------------------------------\n");

    char buf[1024];
    int total = 0, aceitas = 0;
    while (fgets(buf, sizeof(buf), in)) {
        /* strip trailing \n \r */
        size_t n = strlen(buf);
        while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r')) buf[--n] = '\0';

        const char *w = buf;
        if (strcmp(w, "&") == 0 || strcmp(w, "lambda") == 0 || strcmp(w, "λ") == 0) w = "";

        bool ok = simulate_word(afs[idx], w);
        const char *display = (w[0] == '\0') ? "λ" : w;
        fprintf(out, "%-40s %s\n", display, ok ? "ACEITA" : "REJEITADA");

        total++;
        if (ok) aceitas++;
    }

    fprintf(out, "----------------------------------------\n");
    fprintf(out, "Total: %d  |  Aceitas: %d  |  Rejeitadas: %d\n",
            total, aceitas, total - aceitas);

    if (out != stdout) fclose(out);
    fclose(in);

    printf("OK: relatório gravado em %s (%d/%d aceitas)\n",
           out_path ? out_path : "(stdout)", aceitas, total);

    free_many(afs, names, count);
    return 0;
}

/* --validar: o parser já imprime o erro em stderr */
static int run_validate(const char *in_path) {
    char **names = NULL, **keys = NULL;
    int count = 0;
    AF **afs = af_load_json_keys(in_path, &names, &keys, &count);
    if (!afs) return 2;

    printf("OK: %d autômato(s) válido(s)\n", count);
    for (int i = 0; i < count; i++) {
        printf("  %s: %s, %d estado(s) — %s\n", keys[i], type_name(afs[i]->type),
               afs[i]->num_states, names[i]);
        free(keys[i]);
    }
    free(keys);
    free_many(afs, names, count);
    return 0;
}

/* ── main ─────────────────────────────────────────────────────────── */

static void print_usage(void) {
    fprintf(stderr,
        "Uso:\n"
        "  lfa_core <flag> -i <in.json> -o <out.json>\n"
        "  lfa_core --testar-palavra <palavra> -i <in.json>\n"
        "  lfa_core --testar-lote <lote.txt> -i <in.json> -o <relatorio.txt>\n"
        "  lfa_core --validar -i <in.json>\n"
        "\n"
        "Flags:\n"
        "  --remover-mult-iniciais | --remover-lambda | --determinizar\n"
        "  --minimizar | --complemento | --uniao | --intersecao | --subtracao\n"
        "  --testar-palavra <w> | --testar-lote <arquivo.txt>\n");
}

int main(int argc, char **argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);  /* mensagens com acento no terminal do Windows */
#endif
    if (argc < 2) { print_usage(); return 1; }

    const char *flag     = argv[1];
    const char *in_path  = arg_value(argc, argv, "-i");
    const char *out_path = arg_value(argc, argv, "-o");
    g_key = arg_value(argc, argv, "-k");

    if (!in_path) {
        fprintf(stderr, "[lfa_core] Falta '-i <arquivo.json>'.\n");
        return 1;
    }

    if (strcmp(flag, "--validar") == 0) {
        return run_validate(in_path);
    }

    /* Operações unárias */
    if (strcmp(flag, "--remover-mult-iniciais") == 0) {
        if (!out_path) { fprintf(stderr, "[lfa_core] Falta '-o'.\n"); return 1; }
        return run_unary(in_path, out_path, afn_multi_to_afn_lambda, "multi->AFNλ");
    }
    if (strcmp(flag, "--remover-lambda") == 0) {
        if (!out_path) { fprintf(stderr, "[lfa_core] Falta '-o'.\n"); return 1; }
        return run_unary(in_path, out_path, afn_lambda_to_afn, "AFNλ->AFN");
    }
    if (strcmp(flag, "--determinizar") == 0) {
        if (!out_path) { fprintf(stderr, "[lfa_core] Falta '-o'.\n"); return 1; }
        return run_unary(in_path, out_path, afn_to_afd, "AFN->AFD");
    }
    if (strcmp(flag, "--minimizar") == 0) {
        if (!out_path) { fprintf(stderr, "[lfa_core] Falta '-o'.\n"); return 1; }
        return run_unary(in_path, out_path, afd_minimize, "min");
    }
    if (strcmp(flag, "--complemento") == 0) {
        if (!out_path) { fprintf(stderr, "[lfa_core] Falta '-o'.\n"); return 1; }
        return run_unary(in_path, out_path, af_complement, "complemento");
    }

    /* Operações binárias */
    if (strcmp(flag, "--uniao") == 0) {
        if (!out_path) { fprintf(stderr, "[lfa_core] Falta '-o'.\n"); return 1; }
        return run_binary(in_path, out_path, af_union, "uniao");
    }
    if (strcmp(flag, "--intersecao") == 0) {
        if (!out_path) { fprintf(stderr, "[lfa_core] Falta '-o'.\n"); return 1; }
        return run_binary(in_path, out_path, af_intersection, "intersecao");
    }
    if (strcmp(flag, "--subtracao") == 0) {
        if (!out_path) { fprintf(stderr, "[lfa_core] Falta '-o'.\n"); return 1; }
        return run_binary(in_path, out_path, af_subtraction, "subtracao");
    }

    /* Simulação */
    if (strcmp(flag, "--testar-palavra") == 0) {
        if (argc < 3) { fprintf(stderr, "[lfa_core] Falta a palavra.\n"); return 1; }
        return run_test_word(in_path, argv[2]);
    }
    if (strcmp(flag, "--testar-lote") == 0) {
        if (argc < 3) { fprintf(stderr, "[lfa_core] Falta o arquivo .txt.\n"); return 1; }
        if (!out_path) { fprintf(stderr, "[lfa_core] Falta '-o'.\n"); return 1; }
        return run_test_batch(in_path, argv[2], out_path);
    }

    fprintf(stderr, "[lfa_core] Flag desconhecida: '%s'\n", flag);
    print_usage();
    return 1;
}
