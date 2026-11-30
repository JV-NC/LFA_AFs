#include "simulator.h"
#include "af.h"
#include <stdio.h>
#include <string.h>

#define MAX_WORD 4096

/* ── Simulação AFD (determinística) ─────────────────────────────── */

static bool simulate_afd(const AF *af, const char *word) {
    int current = stateset_first(af->initial_states);
    if (current < 0) return false;

    int len = (int)strlen(word);
    for (int i = 0; i < len; i++) {
        char sym[2] = { word[i], '\0' };
        int idx = af_symbol_index(af, sym);
        if (idx < 0) return false;  /* símbolo fora do alfabeto */

        StateSet *dest = af->transitions[current][idx];
        if (stateset_is_empty(dest)) return false;  /* sem transição */

        current = stateset_first(dest);
    }

    return af->is_final[current];
}

/* ── Simulação AFN (BFS sobre conjuntos de estados) ─────────────── */

static bool simulate_afn(const AF *af, const char *word) {
    StateSet *current = stateset_clone(af->initial_states);
    int len = (int)strlen(word);

    for (int i = 0; i < len; i++) {
        char sym[2] = { word[i], '\0' };
        int idx = af_symbol_index(af, sym);
        if (idx < 0) {
            stateset_free(current);
            return false;
        }

        StateSet *next = stateset_create(af->num_states);
        for (int s = 0; s < af->num_states; s++) {
            if (stateset_contains(current, s)) {
                stateset_union_inplace(next, af->transitions[s][idx]);
            }
        }
        stateset_free(current);
        current = next;
    }

    /* Verifica se algum estado atual é final */
    bool accepted = false;
    for (int s = 0; s < af->num_states; s++) {
        if (stateset_contains(current, s) && af->is_final[s]) {
            accepted = true;
            break;
        }
    }
    stateset_free(current);
    return accepted;
}

/* ── Simulação AFN-λ (inclui ε-closure) ─────────────────────────── */

static void epsilon_closure(const AF *af, StateSet *ss) {
    bool changed = true;
    int lambda_idx = LAMBDA_INDEX(af);

    while (changed) {
        changed = false;
        for (int s = 0; s < af->num_states; s++) {
            if (!stateset_contains(ss, s)) continue;
            StateSet *lam = af->transitions[s][lambda_idx];
            for (int d = 0; d < lam->capacity; d++) {
                if (stateset_contains(lam, d) && !stateset_contains(ss, d)) {
                    stateset_add(ss, d);
                    changed = true;
                }
            }
        }
    }
}

static bool simulate_afn_lambda(const AF *af, const char *word) {
    StateSet *current = stateset_clone(af->initial_states);
    epsilon_closure(af, current);

    int len = (int)strlen(word);
    for (int i = 0; i < len; i++) {
        char sym[2] = { word[i], '\0' };
        int idx = af_symbol_index(af, sym);
        if (idx < 0) {
            stateset_free(current);
            return false;
        }

        StateSet *next = stateset_create(af->num_states);
        for (int s = 0; s < af->num_states; s++) {
            if (stateset_contains(current, s)) {
                stateset_union_inplace(next, af->transitions[s][idx]);
            }
        }
        epsilon_closure(af, next);

        stateset_free(current);
        current = next;
    }

    bool accepted = false;
    for (int s = 0; s < af->num_states; s++) {
        if (stateset_contains(current, s) && af->is_final[s]) {
            accepted = true;
            break;
        }
    }
    stateset_free(current);
    return accepted;
}

/* ═══════════════════════════════════════════════════════════════════
 *  API pública
 * ═══════════════════════════════════════════════════════════════════ */

bool simulate_word(const AF *af, const char *word) {
    switch (af->type) {
        case AF_TYPE_AFD:        return simulate_afd(af, word);
        case AF_TYPE_AFN:        return simulate_afn(af, word);
        case AF_TYPE_AFN_LAMBDA: return simulate_afn_lambda(af, word);
    }
    return false;
}

static bool is_empty_word(const char *w) {
    return w[0] == '\0' || strcmp(w, "&") == 0 || strcmp(w, "λ") == 0 || strcmp(w, "lambda") == 0;
}

void simulate_from_terminal(const AF *af) {
    char word[MAX_WORD];
    printf("\n── Teste de palavras (digite 'sair' para encerrar) ──\n");

    while (1) {
        printf("Palavra: ");
        if (!fgets(word, MAX_WORD, stdin)) break;

        /* Remove newline */
        word[strcspn(word, "\r\n")] = '\0';

        if (strcmp(word, "sair") == 0) break;

        /* Palavra vazia (λ): Enter, "&", "λ" ou "lambda", igual à interface */
        const char *test = is_empty_word(word) ? "" : word;
        bool result = simulate_word(af, test);
        printf("  → \"%s\" : %s\n", test[0] ? word : "λ", result ? "ACEITA" : "REJEITA");
    }
}

void simulate_from_file(const AF *af, const char *filepath) {
    FILE *fp = fopen(filepath, "r");
    if (!fp) {
        fprintf(stderr, "[erro] Não foi possível abrir '%s'\n", filepath);
        return;
    }

    char word[MAX_WORD];
    int accepted = 0, rejected = 0;

    printf("\n── Testando palavras de '%s' ──\n", filepath);

    while (fgets(word, MAX_WORD, fp)) {
        word[strcspn(word, "\n\r")] = '\0';

        /* Linha vazia ou "&" = λ, igual ao teste em lote da interface */
        const char *test = is_empty_word(word) ? "" : word;
        bool result = simulate_word(af, test);
        printf("  \"%s\" : %s\n", test[0] ? word : "λ", result ? "ACEITA" : "REJEITA");
        if (result) accepted++; else rejected++;
    }

    printf("── Resultado: %d aceitas, %d rejeitadas ──\n", accepted, rejected);
    fclose(fp);
}
