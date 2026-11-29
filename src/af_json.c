#include "af_json.h"
#include "af_io.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdarg.h>

/* ═══════════════════════════════════════════════════════════════════
 *  Helpers de parsing JSON (focado no formato específico do trabalho)
 * ═══════════════════════════════════════════════════════════════════ */

static const char *skip_ws(const char *p) {
    while (*p && isspace((unsigned char)*p)) p++;
    return p;
}

/* Encontra o delimitador de fechamento correspondente, respeitando
 * aninhamento e strings. p aponta para o delimitador de abertura. */
static const char *match_delim(const char *p, char open, char close) {
    int depth = 1;
    bool in_str = false;
    p++;
    while (*p && depth > 0) {
        if (*p == '\\' && in_str) { p++; if (*p) { p++; continue; } else break; }
        if (*p == '"') in_str = !in_str;
        if (!in_str) {
            if (*p == open) depth++;
            else if (*p == close) depth--;
        }
        if (depth > 0) p++;
    }
    return (depth == 0) ? p : NULL;
}

/* Extrai string entre aspas. p aponta para o '"' de abertura.
 * Avança *pp para após o '"' de fechamento. */
static char *extract_string(const char **pp) {
    const char *p = *pp;
    if (*p != '"') return NULL;
    p++;
    const char *start = p;
    while (*p && !(*p == '"' && *(p - 1) != '\\')) p++;
    if (*p != '"') return NULL;
    int len = (int)(p - start);
    char *s = malloc(len + 1);
    memcpy(s, start, len);
    s[len] = '\0';
    *pp = p + 1;
    return s;
}

/* Encontra "key": <value> dentro de um bloco JSON delimitado.
 * Retorna ponteiro para o início do <value>. */
static const char *find_key_value(const char *start, const char *end, const char *key) {
    char needle[256];
    snprintf(needle, sizeof(needle), "\"%s\"", key);
    size_t nlen = strlen(needle);
    const char *p = start;
    while (p < end) {
        const char *found = strstr(p, needle);
        if (!found || found >= end) return NULL;
        const char *after = skip_ws(found + nlen);
        if (*after == ':') {
            return skip_ws(after + 1);
        }
        p = found + nlen;
    }
    return NULL;
}

/* Imprime "[erro] <contexto>: <mensagem>" em stderr */

static void report(const char *ctx, const char *fmt, ...) {
    va_list ap;
    fprintf(stderr, "[erro] ");
    if (ctx && *ctx) fprintf(stderr, "%s: ", ctx);
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
}

/* Verificador de sintaxe JSON: aponta linha e coluna do primeiro erro */

static const char *jc_err_pos = NULL;
static const char *jc_err_msg = NULL;

static const char *jc_fail(const char *p, const char *msg) {
    if (!jc_err_pos) { jc_err_pos = p; jc_err_msg = msg; }
    return NULL;
}

static const char *jc_string(const char *p) {
    p++; /* pula a aspa de abertura */
    while (*p && *p != '"') {
        if ((unsigned char)*p < 0x20)
            return jc_fail(p, "quebra de linha ou caractere de controle dentro de um texto");
        if (*p == '\\') {
            p++;
            if (*p == 'u') {
                for (int i = 1; i <= 4; i++)
                    if (!isxdigit((unsigned char)p[i])) return jc_fail(p, "escape \\u inválido");
                p += 5;
                continue;
            }
            if (!*p || !strchr("\"\\/bfnrt", *p)) return jc_fail(p, "escape inválido dentro de um texto");
        }
        p++;
    }
    if (*p != '"') return jc_fail(p, "texto sem aspas de fechamento");
    return p + 1;
}

static const char *jc_number(const char *p) {
    const char *s = p;
    if (*p == '-') p++;
    if (!isdigit((unsigned char)*p)) return jc_fail(s, "valor inválido");
    while (isdigit((unsigned char)*p)) p++;
    if (*p == '.') {
        p++;
        if (!isdigit((unsigned char)*p)) return jc_fail(p, "número inválido");
        while (isdigit((unsigned char)*p)) p++;
    }
    if (*p == 'e' || *p == 'E') {
        p++;
        if (*p == '+' || *p == '-') p++;
        if (!isdigit((unsigned char)*p)) return jc_fail(p, "número inválido");
        while (isdigit((unsigned char)*p)) p++;
    }
    return p;
}

/* Retorna ponteiro logo após o valor, ou NULL (erro em jc_err_*) */
static const char *jc_value(const char *p, int depth) {
    p = skip_ws(p);
    if (depth > 64) return jc_fail(p, "aninhamento profundo demais");
    switch (*p) {
    case '{':
        p = skip_ws(p + 1);
        if (*p == '}') return p + 1;
        for (;;) {
            if (*p != '"') return jc_fail(p, "esperado o nome de um campo entre aspas");
            if (!(p = jc_string(p))) return NULL;
            p = skip_ws(p);
            if (*p != ':') return jc_fail(p, "esperado ':' depois do nome do campo");
            if (!(p = jc_value(p + 1, depth + 1))) return NULL;
            p = skip_ws(p);
            if (*p == ',') { p = skip_ws(p + 1); continue; }
            if (*p == '}') return p + 1;
            return jc_fail(p, "esperado ',' ou '}' (vírgula faltando ou chave sem fechar?)");
        }
    case '[':
        p = skip_ws(p + 1);
        if (*p == ']') return p + 1;
        for (;;) {
            if (!(p = jc_value(p, depth + 1))) return NULL;
            p = skip_ws(p);
            if (*p == ',') { p++; continue; }
            if (*p == ']') return p + 1;
            return jc_fail(p, "esperado ',' ou ']' (vírgula faltando ou colchete sem fechar?)");
        }
    case '"':
        return jc_string(p);
    case 't': if (strncmp(p, "true", 4) == 0)  return p + 4; break;
    case 'f': if (strncmp(p, "false", 5) == 0) return p + 5; break;
    case 'n': if (strncmp(p, "null", 4) == 0)  return p + 4; break;
    case '\0':
        return jc_fail(p, "o arquivo terminou antes do fim do JSON");
    default:
        if (*p == '-' || isdigit((unsigned char)*p)) return jc_number(p);
    }
    return jc_fail(p, "valor inválido (texto sem aspas ou vírgula sobrando?)");
}

static void jc_position(const char *text, const char *pos, int *line, int *col) {
    *line = 1; *col = 1;
    for (const char *p = text; p < pos && *p; p++) {
        if (*p == '\n') { (*line)++; *col = 1; }
        else if (((unsigned char)*p & 0xC0) != 0x80) (*col)++; /* conta caracteres UTF-8 */
    }
}


static void free_strings(char **arr, int n) {
    for (int i = 0; i < n; i++) free(arr[i]);
    free(arr);
}

/* Lê ["a", "b"]; *ok = false se algum item não for texto */
static char **parse_string_array(const char *p, int *out_count, bool *ok) {
    *out_count = 0;
    *ok = true;
    if (*p != '[') { *ok = false; return NULL; }
    const char *arr_end = match_delim(p, '[', ']');
    if (!arr_end) { *ok = false; return NULL; }

    p++; /* pula [ */
    char **arr = NULL;
    int cap = 0;

    while (p < arr_end) {
        p = skip_ws(p);
        if (p >= arr_end) break;
        if (*p == ',') { p++; continue; }
        if (*p != '"') { *ok = false; break; }
        char *s = extract_string(&p);
        if (!s) { *ok = false; break; }
        if (*out_count >= cap) {
            cap = cap ? cap * 2 : 8;
            arr = realloc(arr, cap * sizeof(char *));
        }
        arr[(*out_count)++] = s;
    }
    return arr;
}

/* Estrutura para transição lida do JSON */
typedef struct { char *from; char *to; char *symbol; } JsonTrans;

static void free_trans(JsonTrans *t, int n) {
    for (int i = 0; i < n; i++) { free(t[i].from); free(t[i].to); free(t[i].symbol); }
    free(t);
}

/* Lê [[origem, destino, símbolo], ...]; *bad_idx = primeira tripla malformada ou -1 */
static JsonTrans *parse_transitions(const char *p, int *out_count, int *bad_idx) {
    *out_count = 0;
    *bad_idx = -1;
    const char *outer_end = match_delim(p, '[', ']');
    if (!outer_end) { *bad_idx = 0; return NULL; }

    p++; /* pula [ externo */
    JsonTrans *arr = NULL;
    int cap = 0, idx = 0;

    while (p < outer_end) {
        p = skip_ws(p);
        if (p >= outer_end) break;
        if (*p == ',') { p++; continue; }
        if (*p != '[') { *bad_idx = idx; break; }

        const char *inner_end = match_delim(p, '[', ']');
        p++; /* pula [ interno */
        char *f[3] = { NULL, NULL, NULL };
        int n = 0;
        bool only_strings = true;
        while (p < inner_end) {
            p = skip_ws(p);
            if (p >= inner_end) break;
            if (*p == ',') { p++; continue; }
            if (*p != '"') { only_strings = false; break; }
            char *s = extract_string(&p);
            if (n < 3) f[n] = s; else free(s);
            n++;
        }
        p = inner_end + 1;

        if (!only_strings || n != 3) {
            for (int i = 0; i < 3; i++) free(f[i]);
            *bad_idx = idx;
            break;
        }
        if (*out_count >= cap) {
            cap = cap ? cap * 2 : 16;
            arr = realloc(arr, cap * sizeof(JsonTrans));
        }
        arr[*out_count].from   = f[0];
        arr[*out_count].to     = f[1];
        arr[*out_count].symbol = f[2];
        (*out_count)++;
        idx++;
    }
    return arr;
}

/* Mapeia nome de estado para índice */
static int state_index(const char *name, char **states, int n) {
    for (int i = 0; i < n; i++) {
        if (strcmp(name, states[i]) == 0) return i;
    }
    return -1;
}

/* Lambda aceita: "lambda", "λ", "&" ou string vazia "" */
static bool is_lambda_symbol(const char *s) {
    if (!s) return false;
    if (s[0] == '\0') return true;
    if (strcmp(s, "lambda") == 0) return true;
    if (strcmp(s, "λ") == 0) return true;
    if (strcmp(s, "&") == 0) return true;
    return false;
}

/* Detecta tipo do autômato a partir das transições */
static AFType detect_type(JsonTrans *trans, int ntrans, char **states, int nstates,
                          char **symbols, int nsymbols) {
    /* Verifica se há transição lambda */
    for (int i = 0; i < ntrans; i++) {
        if (is_lambda_symbol(trans[i].symbol)) {
            return AF_TYPE_AFN_LAMBDA;
        }
    }

    /* Verifica se é não-determinístico: mesmo (estado, símbolo) com destinos diferentes */
    for (int s = 0; s < nstates; s++) {
        for (int a = 0; a < nsymbols; a++) {
            int count = 0;
            for (int t = 0; t < ntrans; t++) {
                if (state_index(trans[t].from, states, nstates) == s &&
                    strcmp(trans[t].symbol, symbols[a]) == 0) {
                    count++;
                }
            }
            if (count > 1) return AF_TYPE_AFN;
        }
    }

    return AF_TYPE_AFD;
}

/* Procura um campo obrigatório que deve ser uma lista */
static const char *require_list(const char *s, const char *e, const char *ctx, const char *key) {
    const char *v = find_key_value(s, e, key);
    if (!v) { report(ctx, "campo obrigatório \"%s\" não encontrado.", key); return NULL; }
    if (*v != '[') { report(ctx, "o campo \"%s\" deve ser uma lista, ex.: [ ... ].", key); return NULL; }
    return v;
}

/* Marca os estados da lista em flags[]; falha se algum não foi declarado */
static bool mark_states(char **names, int n, char **states, int nst, bool *flags,
                        const char *ctx, const char *what) {
    for (int i = 0; i < n; i++) {
        int idx = state_index(names[i], states, nst);
        if (idx < 0) {
            report(ctx, "%s \"%s\" não foi declarado em \"estados\".", what, names[i]);
            return false;
        }
        flags[idx] = true;
    }
    return true;
}

/* Valida e monta um autômato; ctx ("automato1"...) aparece nas mensagens de erro */

static AF *parse_one_automaton(const char *obj_start, const char *obj_end,
                               const char *ctx, char **out_name) {
    AF *af = NULL;
    char **symbols = NULL, **states = NULL, **list = NULL;
    int nsym = 0, nst = 0, nlist = 0;
    JsonTrans *trans = NULL;
    int ntrans = 0, bad = -1, ninit = 0;
    bool *is_init = NULL, *is_fin = NULL;
    bool ok;
    const char *v, *v_one, *v_many;

    /* ── alfabeto ── */
    if (!(v = require_list(obj_start, obj_end, ctx, "alfabeto"))) goto done;
    symbols = parse_string_array(v, &nsym, &ok);
    if (!ok) { report(ctx, "\"alfabeto\" deve conter só textos entre aspas, ex.: [\"a\", \"b\"]."); goto done; }
    if (nsym == 0) { report(ctx, "\"alfabeto\" está vazio; declare pelo menos um símbolo."); goto done; }
    for (int i = 0; i < nsym; i++) {
        if (is_lambda_symbol(symbols[i])) {
            report(ctx, "\"%s\" é reservado para λ e não pode estar no alfabeto.", symbols[i]);
            goto done;
        }
        if (strlen(symbols[i]) != 1) {
            report(ctx, "símbolo \"%s\" do alfabeto é inválido: cada símbolo deve ter exatamente 1 caractere.", symbols[i]);
            goto done;
        }
        if (isspace((unsigned char)symbols[i][0])) {
            report(ctx, "espaço não pode ser símbolo do alfabeto.");
            goto done;
        }
        for (int j = 0; j < i; j++) {
            if (strcmp(symbols[i], symbols[j]) == 0) {
                report(ctx, "símbolo \"%s\" aparece repetido no alfabeto.", symbols[i]);
                goto done;
            }
        }
    }

    /* ── estados ── */
    if (!(v = require_list(obj_start, obj_end, ctx, "estados"))) goto done;
    states = parse_string_array(v, &nst, &ok);
    if (!ok) { report(ctx, "\"estados\" deve conter só textos entre aspas, ex.: [\"q0\", \"q1\"]."); goto done; }
    if (nst == 0) { report(ctx, "\"estados\" está vazio; declare pelo menos um estado."); goto done; }
    for (int i = 0; i < nst; i++) {
        if (states[i][0] == '\0') { report(ctx, "há um estado com nome vazio em \"estados\"."); goto done; }
        for (int j = 0; j < i; j++) {
            if (strcmp(states[i], states[j]) == 0) {
                report(ctx, "estado \"%s\" foi declarado mais de uma vez em \"estados\".", states[i]);
                goto done;
            }
        }
    }
    is_init = calloc(nst, sizeof(bool));
    is_fin  = calloc(nst, sizeof(bool));

    /* ── estados iniciais ── */
    v_one  = find_key_value(obj_start, obj_end, "estado-inicial");
    v_many = find_key_value(obj_start, obj_end, "estados-iniciais");
    if (!v_one && !v_many) {
        report(ctx, "campo obrigatório \"estado-inicial\" (ou \"estados-iniciais\") não encontrado.");
        goto done;
    }
    if (v_one) {
        if (*v_one == '"') {
            const char *q = v_one;
            char *name = extract_string(&q);
            ok = mark_states(&name, 1, states, nst, is_init, ctx, "estado inicial");
            free(name);
            if (!ok) goto done;
        } else if (*v_one == '[') {
            list = parse_string_array(v_one, &nlist, &ok);
            if (!ok) { report(ctx, "\"estado-inicial\" deve ser um texto, ex.: \"q0\"."); goto done; }
            if (!mark_states(list, nlist, states, nst, is_init, ctx, "estado inicial")) goto done;
            free_strings(list, nlist); list = NULL; nlist = 0;
        } else {
            report(ctx, "\"estado-inicial\" deve ser um texto, ex.: \"q0\".");
            goto done;
        }
    }
    if (v_many) {
        list = parse_string_array(v_many, &nlist, &ok);
        if (!ok) { report(ctx, "\"estados-iniciais\" deve ser uma lista de textos, ex.: [\"q0\"]."); goto done; }
        if (!mark_states(list, nlist, states, nst, is_init, ctx, "estado inicial")) goto done;
        free_strings(list, nlist); list = NULL; nlist = 0;
    }
    for (int i = 0; i < nst; i++) if (is_init[i]) ninit++;
    if (ninit == 0) { report(ctx, "nenhum estado inicial foi informado."); goto done; }

    /* ── estados finais ── */
    if (!(v = require_list(obj_start, obj_end, ctx, "estados-finais"))) goto done;
    list = parse_string_array(v, &nlist, &ok);
    if (!ok) { report(ctx, "\"estados-finais\" deve conter só textos entre aspas."); goto done; }
    if (!mark_states(list, nlist, states, nst, is_fin, ctx, "estado final")) goto done;
    free_strings(list, nlist); list = NULL; nlist = 0;

    /* ── transições ── */
    if (!(v = require_list(obj_start, obj_end, ctx, "transicoes"))) goto done;
    trans = parse_transitions(v, &ntrans, &bad);
    if (bad >= 0) {
        report(ctx, "a transição nº %d é inválida: use exatamente [\"origem\", \"destino\", \"símbolo\"].", bad + 1);
        goto done;
    }
    for (int t = 0; t < ntrans; t++) {
        JsonTrans *tr = &trans[t];
        if (state_index(tr->from, states, nst) < 0) {
            report(ctx, "transição %s --%s--> %s: estado de origem '%s' não foi declarado em \"estados\".",
                   tr->from, tr->symbol, tr->to, tr->from);
            goto done;
        }
        if (state_index(tr->to, states, nst) < 0) {
            report(ctx, "transição %s --%s--> %s: estado de destino '%s' não foi declarado em \"estados\".",
                   tr->from, tr->symbol, tr->to, tr->to);
            goto done;
        }
        if (!is_lambda_symbol(tr->symbol)) {
            bool in_alpha = false;
            for (int a = 0; a < nsym; a++) if (strcmp(tr->symbol, symbols[a]) == 0) in_alpha = true;
            if (!in_alpha) {
                report(ctx, "transição %s --%s--> %s: o símbolo '%s' não pertence ao alfabeto (use \"&\" para λ).",
                       tr->from, tr->symbol, tr->to, tr->symbol);
                goto done;
            }
        }
    }

    /* ── tudo válido: monta o AF ── */
    af = af_create(detect_type(trans, ntrans, states, nst, symbols, nsym), nst, nsym, symbols);
    if (!af) { report(ctx, "memória insuficiente."); goto done; }

    for (int i = 0; i < nst; i++) {
        if (is_init[i]) stateset_add(af->initial_states, i);
        af->is_final[i] = is_fin[i];
    }

    /* Com 2+ iniciais é AFN, mesmo com transições determinísticas */
    if (af->type == AF_TYPE_AFD && ninit > 1) af->type = AF_TYPE_AFN;

    for (int t = 0; t < ntrans; t++) {
        int from = state_index(trans[t].from, states, nst);
        int to   = state_index(trans[t].to,   states, nst);
        int sym  = is_lambda_symbol(trans[t].symbol) ? LAMBDA_INDEX(af)
                                                     : af_symbol_index(af, trans[t].symbol);
        af_add_transition(af, from, sym, to);
    }

    /* ── descricao → nome ── */
    if (out_name) {
        v = find_key_value(obj_start, obj_end, "descricao");
        *out_name = (v && *v == '"') ? extract_string(&v) : strdup("automato");
    }

done:
    free_trans(trans, ntrans);
    free_strings(list, nlist);
    free_strings(states, nst);
    free_strings(symbols, nsym);
    free(is_init);
    free(is_fin);
    return af;
}

/* Carrega o arquivo; qualquer erro recusa o arquivo inteiro (retorna NULL) */

AF **af_load_json_keys(const char *filepath, char ***out_names, char ***out_keys, int *out_count) {
    *out_count = 0;
    *out_names = NULL;
    if (out_keys) *out_keys = NULL;

    FILE *fp = fopen(filepath, "rb");
    if (!fp) {
        report(filepath, "não foi possível abrir o arquivo.");
        return NULL;
    }

    /* Lê arquivo inteiro */
    fseek(fp, 0, SEEK_END);
    long fsize = ftell(fp);
    rewind(fp);
    char *json = malloc(fsize + 1);
    if (!json) { fclose(fp); return NULL; }
    size_t nread = fread(json, 1, fsize, fp);
    json[nread] = '\0';
    fclose(fp);

    AF **afs = NULL;
    char **names = NULL, **keys = NULL;
    int count = 0, cap = 0;
    bool ok = true;
    const char *start, *end, *p;
    int line, col;

    if (strlen(json) != nread) {
        report(filepath, "o arquivo contém bytes nulos; salve-o como texto UTF-8.");
        ok = false; goto finish;
    }

    /* Ignora BOM UTF-8 */
    start = json;
    if ((unsigned char)start[0] == 0xEF && (unsigned char)start[1] == 0xBB && (unsigned char)start[2] == 0xBF)
        start += 3;
    start = skip_ws(start);

    if (*start == '\0') { report(filepath, "o arquivo está vazio."); ok = false; goto finish; }
    if (*start != '{') {
        report(filepath, "o JSON deve começar com '{' e conter \"automato1\" (e opcionalmente \"automato2\").");
        ok = false; goto finish;
    }

    /* Sintaxe do arquivo inteiro */
    jc_err_pos = NULL;
    jc_err_msg = NULL;
    end = jc_value(start, 0);
    if (!end) {
        jc_position(json, jc_err_pos, &line, &col);
        report(filepath, "JSON inválido na linha %d, coluna %d: %s.", line, col, jc_err_msg);
        ok = false; goto finish;
    }
    if (*skip_ws(end) != '\0') {
        jc_position(json, skip_ws(end), &line, &col);
        report(filepath, "conteúdo extra depois do fim do JSON (linha %d, coluna %d).", line, col);
        ok = false; goto finish;
    }

    /* Raiz: só "automato1", "automato2"... */
    p = skip_ws(start + 1);
    while (*p == '"') {
        char *key = extract_string(&p);
        p = skip_ws(p) + 1;                 /* pula ':' */
        const char *val = skip_ws(p);
        const char *val_end = jc_value(val, 0);

        if (strncmp(key, "automato", 8) != 0) {
            report(filepath, "o campo \"%s\" não é permitido na raiz; use apenas \"automato1\", \"automato2\"...", key);
            free(key); ok = false; break;
        }
        if (*val != '{') {
            report(key, "deve ser um objeto { ... } com alfabeto, estados, transições etc.");
            free(key); ok = false; break;
        }

        char *af_name = NULL;
        AF *af = parse_one_automaton(val, val_end - 1, key, &af_name);
        if (!af) { free(key); ok = false; break; }

        if (count >= cap) {
            cap = cap ? cap * 2 : 4;
            afs   = realloc(afs,   cap * sizeof(AF *));
            names = realloc(names, cap * sizeof(char *));
            keys  = realloc(keys,  cap * sizeof(char *));
        }
        afs[count]   = af;
        names[count] = af_name ? af_name : strdup("automato");
        keys[count]  = key;
        count++;

        p = skip_ws(val_end);
        if (*p == ',') p = skip_ws(p + 1);
    }

    if (ok && count == 0) {
        report(filepath, "nenhum autômato encontrado; o arquivo precisa ter a chave \"automato1\".");
        ok = false;
    }

finish:
    free(json);
    if (!ok) {
        for (int i = 0; i < count; i++) { af_free(afs[i]); free(names[i]); free(keys[i]); }
        free(afs);
        free(names);
        free(keys);
        return NULL;
    }
    *out_count = count;
    *out_names = names;
    if (out_keys) {
        *out_keys = keys;
    } else {
        for (int i = 0; i < count; i++) free(keys[i]);
        free(keys);
    }
    return afs;
}

AF **af_load_json(const char *filepath, char ***out_names, int *out_count) {
    return af_load_json_keys(filepath, out_names, NULL, out_count);
}

/* ═══════════════════════════════════════════════════════════════════
 *  af_save_json — salva autômatos em formato JSON
 * ═══════════════════════════════════════════════════════════════════ */

static const char *type_str_json(AFType t) {
    switch (t) {
        case AF_TYPE_AFD:        return "AFD";
        case AF_TYPE_AFN:        return "AFN";
        case AF_TYPE_AFN_LAMBDA: return "AFN-LAMBDA";
    }
    return "AFD";
}

int af_save_json(AF **afs, const char **names, int count, const char *filepath) {
    FILE *fp = fopen(filepath, "w");
    if (!fp) {
        fprintf(stderr, "[erro] Não foi possível criar '%s'\n", filepath);
        return -1;
    }

    fprintf(fp, "{\n");

    for (int n = 0; n < count; n++) {
        const AF *af = afs[n];
        fprintf(fp, "  \"automato%d\": {\n", n + 1);

        /* tipo (campo extra para preservar informação) */
        fprintf(fp, "    \"tipo\": \"%s\",\n", type_str_json(af->type));

        /* alfabeto */
        fprintf(fp, "    \"alfabeto\": [");
        for (int i = 0; i < af->num_symbols; i++) {
            fprintf(fp, "%s\"%s\"", i ? ", " : "", af->symbols[i]);
        }
        fprintf(fp, "],\n");

        /* estados */
        fprintf(fp, "    \"estados\": [");
        for (int i = 0; i < af->num_states; i++) {
            fprintf(fp, "%s\"q%d\"", i ? ", " : "", i);
        }
        fprintf(fp, "],\n");

        /* estados-finais */
        fprintf(fp, "    \"estados-finais\": [");
        {
            bool first = true;
            for (int i = 0; i < af->num_states; i++) {
                if (af->is_final[i]) {
                    fprintf(fp, "%s\"q%d\"", first ? "" : ", ", i);
                    first = false;
                }
            }
        }
        fprintf(fp, "],\n");

        /* estado-inicial */
        {
            int init = stateset_first(af->initial_states);
            fprintf(fp, "    \"estado-inicial\": \"q%d\",\n", init >= 0 ? init : 0);
        }

        /* Se há múltiplos iniciais, adiciona campo extra */
        if (af->initial_states->count > 1) {
            fprintf(fp, "    \"estados-iniciais\": [");
            bool first = true;
            for (int i = 0; i < af->num_states; i++) {
                if (stateset_contains(af->initial_states, i)) {
                    fprintf(fp, "%s\"q%d\"", first ? "" : ", ", i);
                    first = false;
                }
            }
            fprintf(fp, "],\n");
        }

        /* transições */
        fprintf(fp, "    \"transicoes\": [\n");
        {
            bool first_trans = true;
            for (int s = 0; s < af->num_states; s++) {
                for (int a = 0; a < af->trans_cols; a++) {
                    StateSet *dest = af->transitions[s][a];
                    for (int d = 0; d < dest->capacity; d++) {
                        if (stateset_contains(dest, d)) {
                            const char *sym_name;
                            if (af->type == AF_TYPE_AFN_LAMBDA && a == LAMBDA_INDEX(af)) {
                                sym_name = "&";
                            } else {
                                sym_name = af->symbols[a];
                            }
                            fprintf(fp, "%s      [\"q%d\", \"q%d\", \"%s\"]",
                                    first_trans ? "" : ",\n", s, d, sym_name);
                            first_trans = false;
                        }
                    }
                }
            }
            fprintf(fp, "\n    ],\n");
        }

        /* descricao */
        fprintf(fp, "    \"descricao\": \"%s\"\n", names[n] ? names[n] : "automato");

        fprintf(fp, "  }%s\n", (n < count - 1) ? "," : "");
    }

    fprintf(fp, "}\n");
    fclose(fp);
    return 0;
}
