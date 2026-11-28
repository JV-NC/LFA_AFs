#include "af_json.h"
#include "af_io.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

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

/* Parseia array JSON de strings: ["a", "b", "c"]
 * p aponta para '['. Retorna array de strings alocadas. */
static char **parse_string_array(const char *p, int *out_count) {
    *out_count = 0;
    if (*p != '[') return NULL;
    const char *arr_end = match_delim(p, '[', ']');
    if (!arr_end) return NULL;

    p++; /* pula [ */
    char **arr = NULL;
    int cap = 0;

    while (p < arr_end) {
        p = skip_ws(p);
        if (p >= arr_end) break;
        if (*p == '"') {
            char *s = extract_string(&p);
            if (s) {
                if (*out_count >= cap) {
                    cap = cap ? cap * 2 : 8;
                    arr = realloc(arr, cap * sizeof(char *));
                }
                arr[(*out_count)++] = s;
            }
        } else {
            p++;
        }
    }
    return arr;
}

/* Estrutura para transição lida do JSON */
typedef struct { char *from; char *to; char *symbol; } JsonTrans;

/* Parseia array de transições: [["q0","q1","a"], ...]
 * Formato: [origem, destino, símbolo] */
static JsonTrans *parse_transitions(const char *p, int *out_count) {
    *out_count = 0;
    if (*p != '[') return NULL;
    const char *outer_end = match_delim(p, '[', ']');
    if (!outer_end) return NULL;

    p++; /* pula [ externo */
    JsonTrans *arr = NULL;
    int cap = 0;

    while (p < outer_end) {
        p = skip_ws(p);
        if (p >= outer_end) break;
        if (*p == '[') {
            /* Array interno: ["from", "to", "sym"] */
            const char *inner_end = match_delim(p, '[', ']');
            if (!inner_end) { p++; continue; }
            p++; /* pula [ interno */

            char *fields[3] = {NULL, NULL, NULL};
            int fi = 0;
            while (p < inner_end && fi < 3) {
                p = skip_ws(p);
                if (*p == '"') {
                    fields[fi++] = extract_string(&p);
                } else {
                    p++;
                }
            }
            p = inner_end + 1; /* pula ] interno */

            if (fi == 3) {
                if (*out_count >= cap) {
                    cap = cap ? cap * 2 : 16;
                    arr = realloc(arr, cap * sizeof(JsonTrans));
                }
                arr[*out_count].from   = fields[0];
                arr[*out_count].to     = fields[1];
                arr[*out_count].symbol = fields[2];
                (*out_count)++;
            } else {
                for (int i = 0; i < fi; i++) free(fields[i]);
            }
        } else {
            p++;
        }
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

/* ═══════════════════════════════════════════════════════════════════
 *  Parseia um único bloco de autômato JSON → AF*
 * ═══════════════════════════════════════════════════════════════════ */

static AF *parse_one_automaton(const char *obj_start, const char *obj_end, char **out_name) {
    /* ── alfabeto ── */
    const char *val = find_key_value(obj_start, obj_end, "alfabeto");
    if (!val) { fprintf(stderr, "[json] Campo 'alfabeto' não encontrado\n"); return NULL; }
    int num_symbols;
    char **symbols = parse_string_array(val, &num_symbols);
    if (!symbols || num_symbols == 0) { fprintf(stderr, "[json] Alfabeto vazio\n"); return NULL; }

    /* ── estados ── */
    val = find_key_value(obj_start, obj_end, "estados");
    if (!val) { fprintf(stderr, "[json] Campo 'estados' não encontrado\n"); goto fail_sym; }
    int num_states;
    char **state_names = parse_string_array(val, &num_states);
    if (!state_names || num_states == 0) { fprintf(stderr, "[json] Estados vazio\n"); goto fail_sym; }

    /* ── transições (parsear antes de criar AF para detectar tipo) ── */
    val = find_key_value(obj_start, obj_end, "transicoes");
    int ntrans = 0;
    JsonTrans *trans = NULL;
    if (val) trans = parse_transitions(val, &ntrans);

    /* ── detectar tipo ── */
    AFType type = detect_type(trans, ntrans, state_names, num_states, symbols, num_symbols);

    /* ── criar AF ── */
    AF *af = af_create(type, num_states, num_symbols, symbols);
    if (!af) goto fail_all;

    /* ── estado-inicial (singular) ── */
    val = find_key_value(obj_start, obj_end, "estado-inicial");
    if (val && *val == '"') {
        char *init_name = extract_string(&val);
        if (init_name) {
            int idx = state_index(init_name, state_names, num_states);
            if (idx >= 0) stateset_add(af->initial_states, idx);
            free(init_name);
        }
    }

    /* ── estados-iniciais (plural, suporte extra) ── */
    val = find_key_value(obj_start, obj_end, "estados-iniciais");
    if (val && *val == '[') {
        int ninit;
        char **inits = parse_string_array(val, &ninit);
        for (int i = 0; i < ninit; i++) {
            int idx = state_index(inits[i], state_names, num_states);
            if (idx >= 0) stateset_add(af->initial_states, idx);
            free(inits[i]);
        }
        free(inits);
    }

    /* ── estados-finais ── */
    val = find_key_value(obj_start, obj_end, "estados-finais");
    if (val && *val == '[') {
        int nfin;
        char **fins = parse_string_array(val, &nfin);
        for (int i = 0; i < nfin; i++) {
            int idx = state_index(fins[i], state_names, num_states);
            if (idx >= 0 && idx < num_states) af->is_final[idx] = true;
            free(fins[i]);
        }
        free(fins);
    }

    /* ── transições ── */
    for (int t = 0; t < ntrans; t++) {
        int from = state_index(trans[t].from, state_names, num_states);
        int to   = state_index(trans[t].to,   state_names, num_states);

        int sym_idx;
        if (is_lambda_symbol(trans[t].symbol)) {
            sym_idx = LAMBDA_INDEX(af);
        } else {
            sym_idx = af_symbol_index(af, trans[t].symbol);
        }

        if (from >= 0 && to >= 0 && sym_idx >= 0) {
            af_add_transition(af, from, sym_idx, to);
        } else {
            fprintf(stderr, "[json] Transição ignorada: %s --%s--> %s\n",
                    trans[t].from, trans[t].symbol, trans[t].to);
        }
    }

    /* ── descricao → nome ── */
    val = find_key_value(obj_start, obj_end, "descricao");
    if (val && *val == '"' && out_name) {
        *out_name = extract_string(&val);
    } else if (out_name) {
        *out_name = strdup("automato");
    }

    /* cleanup */
    for (int i = 0; i < ntrans; i++) {
        free(trans[i].from); free(trans[i].to); free(trans[i].symbol);
    }
    free(trans);
    for (int i = 0; i < num_states; i++) free(state_names[i]);
    free(state_names);
    for (int i = 0; i < num_symbols; i++) free(symbols[i]);
    free(symbols);
    return af;

fail_all:
    for (int i = 0; i < ntrans; i++) {
        free(trans[i].from); free(trans[i].to); free(trans[i].symbol);
    }
    free(trans);
    for (int i = 0; i < num_states; i++) free(state_names[i]);
    free(state_names);
fail_sym:
    for (int i = 0; i < num_symbols; i++) free(symbols[i]);
    free(symbols);
    return NULL;
}

/* ═══════════════════════════════════════════════════════════════════
 *  af_load_json — carrega todos os autômatos de um arquivo JSON
 * ═══════════════════════════════════════════════════════════════════ */

AF **af_load_json(const char *filepath, char ***out_names, int *out_count) {
    *out_count = 0;
    *out_names = NULL;

    FILE *fp = fopen(filepath, "r");
    if (!fp) {
        fprintf(stderr, "[erro] Não foi possível abrir '%s'\n", filepath);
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
    char **names = NULL;
    int count = 0;
    int cap = 0;

    /* Procura chaves "automato1", "automato2", ... ou qualquer "automato*" */
    const char *p = json;
    while (*p) {
        const char *key_start = strstr(p, "\"automato");
        if (!key_start) break;

        /* Encontra o nome completo da chave */
        key_start++; /* pula " de abertura */
        const char *key_end = strchr(key_start, '"');
        if (!key_end) break;

        /* Avança até o valor (o objeto {}) */
        const char *after = skip_ws(key_end + 1);
        if (*after != ':') { p = key_end + 1; continue; }
        after = skip_ws(after + 1);
        if (*after != '{') { p = after; continue; }

        /* Encontra o {} correspondente */
        const char *obj_end = match_delim(after, '{', '}');
        if (!obj_end) break;

        /* Parseia o autômato */
        char *af_name = NULL;
        AF *af = parse_one_automaton(after, obj_end, &af_name);
        if (af) {
            if (count >= cap) {
                cap = cap ? cap * 2 : 4;
                afs   = realloc(afs,   cap * sizeof(AF *));
                names = realloc(names, cap * sizeof(char *));
            }
            afs[count]   = af;
            names[count] = af_name ? af_name : strdup("automato");
            count++;
        } else {
            free(af_name);
        }

        p = obj_end + 1;
    }

    free(json);
    *out_count = count;
    *out_names = names;
    return afs;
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
