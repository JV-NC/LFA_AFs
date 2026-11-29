#include "af_io.h"
#include <string.h>
#include <ctype.h>

#define MAX_LINE 4096

/* ── helpers internos ───────────────────────────────────────────── */

static char *trim(char *s) {
    while (isspace((unsigned char)*s)) s++;
    char *end = s + strlen(s) - 1;
    while (end > s && isspace((unsigned char)*end)) *end-- = '\0';
    return s;
}

/* Lê próxima linha não-vazia e que não é comentário (#) */
static char *next_line(FILE *fp, char *buf, int size) {
    while (fgets(buf, size, fp)) {
        char *t = trim(buf);
        if (*t != '\0' && *t != '#') return t;
    }
    return NULL;
}

static AFType parse_type(const char *s) {
    if (strstr(s, "AFN-LAMBDA") || strstr(s, "AFN_LAMBDA") || strstr(s, "afn-lambda"))
        return AF_TYPE_AFN_LAMBDA;
    if (strstr(s, "AFN") || strstr(s, "afn"))
        return AF_TYPE_AFN;
    return AF_TYPE_AFD;
}

static const char *type_str(AFType t) {
    switch (t) {
        case AF_TYPE_AFD:        return "AFD";
        case AF_TYPE_AFN:        return "AFN";
        case AF_TYPE_AFN_LAMBDA: return "AFN-LAMBDA";
    }
    return "UNKNOWN";
}

/* ═══════════════════════════════════════════════════════════════════
 *  Carregar AF de arquivo
 * ═══════════════════════════════════════════════════════════════════ */

AF *af_load(const char *filepath) {
    FILE *fp = fopen(filepath, "r");
    if (!fp) {
        fprintf(stderr, "[erro] Não foi possível abrir '%s'\n", filepath);
        return NULL;
    }

    char line[MAX_LINE];
    char *trimmed;

    /* Linha 1: tipo */
    trimmed = next_line(fp, line, MAX_LINE);
    if (!trimmed) { fclose(fp); return NULL; }
    AFType type = parse_type(trimmed);

    /* Linha 2: num_states */
    trimmed = next_line(fp, line, MAX_LINE);
    if (!trimmed) { fclose(fp); return NULL; }
    int num_states = atoi(trimmed);

    /* Linha 3: símbolos */
    trimmed = next_line(fp, line, MAX_LINE);
    if (!trimmed) { fclose(fp); return NULL; }

    /* Conta símbolos */
    int num_symbols = 0;
    char *tmp = strdup(trimmed);
    char *tok = strtok(tmp, " \t");
    while (tok) { num_symbols++; tok = strtok(NULL, " \t"); }
    free(tmp);

    /* Aloca e preenche symbols[] */
    char **symbols = calloc(num_symbols, sizeof(char *));
    tmp = strdup(trimmed);
    tok = strtok(tmp, " \t");
    for (int i = 0; tok; i++) {
        symbols[i] = strdup(tok);
        tok = strtok(NULL, " \t");
    }
    free(tmp);

    AF *af = af_create(type, num_states, num_symbols, symbols);

    for (int i = 0; i < num_symbols; i++) free(symbols[i]);
    free(symbols);

    /* Linha 4: estados iniciais */
    trimmed = next_line(fp, line, MAX_LINE);
    if (!trimmed) { fclose(fp); af_free(af); return NULL; }
    tok = strtok(trimmed, " \t");
    while (tok) {
        stateset_add(af->initial_states, atoi(tok));
        tok = strtok(NULL, " \t");
    }

    /* AFD só pode ter um estado inicial: com 2+ iniciais trata como AFN */
    if (af->type == AF_TYPE_AFD && af->initial_states->count > 1) {
        af->type = AF_TYPE_AFN;
    }

    /* Linha 5: estados finais */
    trimmed = next_line(fp, line, MAX_LINE);
    if (!trimmed) { fclose(fp); af_free(af); return NULL; }
    tok = strtok(trimmed, " \t");
    while (tok) {
        int st = atoi(tok);
        if (st >= 0 && st < num_states) af->is_final[st] = true;
        tok = strtok(NULL, " \t");
    }

    /* Restante: transições  "origem símbolo destino" */
    while (fgets(line, MAX_LINE, fp)) {
        char *l = trim(line);
        if (*l == '\0' || *l == '#') continue;   /* vazio ou comentário */

        int from, to;
        char sym[256];
        if (sscanf(l, "%d %255s %d", &from, sym, &to) != 3) continue;

        int idx = af_symbol_index(af, sym);
        if (idx < 0) {
            fprintf(stderr, "[aviso] Símbolo '%s' ignorado (não está no alfabeto)\n", sym);
            continue;
        }
        af_add_transition(af, from, idx, to);
    }

    fclose(fp);
    return af;
}

/* ═══════════════════════════════════════════════════════════════════
 *  Salvar AF em arquivo
 * ═══════════════════════════════════════════════════════════════════ */

int af_save(const AF *af, const char *filepath) {
    FILE *fp = fopen(filepath, "w");
    if (!fp) {
        fprintf(stderr, "[erro] Não foi possível criar '%s'\n", filepath);
        return -1;
    }

    /* Tipo */
    fprintf(fp, "%s\n", type_str(af->type));

    /* Número de estados */
    fprintf(fp, "%d\n", af->num_states);

    /* Alfabeto */
    for (int i = 0; i < af->num_symbols; i++) {
        fprintf(fp, "%s%s", af->symbols[i], (i < af->num_symbols - 1) ? " " : "\n");
    }

    /* Estados iniciais */
    {
        bool first = true;
        for (int i = 0; i < af->num_states; i++) {
            if (stateset_contains(af->initial_states, i)) {
                fprintf(fp, "%s%d", first ? "" : " ", i);
                first = false;
            }
        }
        fprintf(fp, "\n");
    }

    /* Estados finais */
    {
        bool first = true;
        for (int i = 0; i < af->num_states; i++) {
            if (af->is_final[i]) {
                fprintf(fp, "%s%d", first ? "" : " ", i);
                first = false;
            }
        }
        fprintf(fp, "\n");
    }

    /* Transições */
    for (int s = 0; s < af->num_states; s++) {
        for (int a = 0; a < af->trans_cols; a++) {
            StateSet *dest = af->transitions[s][a];
            for (int d = 0; d < dest->capacity; d++) {
                if (stateset_contains(dest, d)) {
                    const char *sym_name;
                    if (af->type == AF_TYPE_AFN_LAMBDA && a == LAMBDA_INDEX(af)) {
                        sym_name = "lambda";
                    } else {
                        sym_name = af->symbols[a];
                    }
                    fprintf(fp, "%d %s %d\n", s, sym_name, d);
                }
            }
        }
    }

    fclose(fp);
    return 0;
}

/* ═══════════════════════════════════════════════════════════════════
 *  Impressão formatada
 * ═══════════════════════════════════════════════════════════════════ */

void af_print(const AF *af, FILE *out) {
    fprintf(out, "═══ Autômato (%s) ═══\n", type_str(af->type));
    fprintf(out, "Estados: %d\n", af->num_states);

    fprintf(out, "Alfabeto: {");
    for (int i = 0; i < af->num_symbols; i++) {
        fprintf(out, "%s%s", af->symbols[i], (i < af->num_symbols - 1) ? ", " : "");
    }
    fprintf(out, "}\n");

    fprintf(out, "Iniciais: {");
    {
        bool first = true;
        for (int i = 0; i < af->num_states; i++) {
            if (stateset_contains(af->initial_states, i)) {
                fprintf(out, "%s%d", first ? "" : ", ", i);
                first = false;
            }
        }
    }
    fprintf(out, "}\n");

    fprintf(out, "Finais: {");
    {
        bool first = true;
        for (int i = 0; i < af->num_states; i++) {
            if (af->is_final[i]) {
                fprintf(out, "%s%d", first ? "" : ", ", i);
                first = false;
            }
        }
    }
    fprintf(out, "}\n");

    af_print_table(af, out);
}

void af_print_table(const AF *af, FILE *out) {
    fprintf(out, "\nTabela de transições:\n");

    /* Cabeçalho */
    fprintf(out, "%8s", "Estado");
    for (int a = 0; a < af->trans_cols; a++) {
        if (af->type == AF_TYPE_AFN_LAMBDA && a == LAMBDA_INDEX(af)) {
            fprintf(out, " | %8s", "λ");
        } else {
            fprintf(out, " | %8s", af->symbols[a]);
        }
    }
    fprintf(out, "\n");

    /* Separador */
    fprintf(out, "--------");
    for (int a = 0; a < af->trans_cols; a++) {
        fprintf(out, "-+----------");
    }
    fprintf(out, "\n");

    /* Linhas */
    for (int s = 0; s < af->num_states; s++) {
        /* Marcadores: → inicial, * final */
        char prefix[4] = "  ";
        if (stateset_contains(af->initial_states, s)) prefix[0] = '>';
        if (af->is_final[s]) prefix[1] = '*';

        fprintf(out, "%s q%-4d", prefix, s);
        for (int a = 0; a < af->trans_cols; a++) {
            StateSet *dest = af->transitions[s][a];
            fprintf(out, " | ");
            if (stateset_is_empty(dest)) {
                fprintf(out, "%8s", "∅");
            } else {
                char buf[256] = "{";
                bool first = true;
                for (int d = 0; d < dest->capacity; d++) {
                    if (stateset_contains(dest, d)) {
                        char tmp[16];
                        snprintf(tmp, sizeof(tmp), "%s%d", first ? "" : ",", d);
                        strcat(buf, tmp);
                        first = false;
                    }
                }
                strcat(buf, "}");
                fprintf(out, "%8s", buf);
            }
        }
        fprintf(out, "\n");
    }
}
