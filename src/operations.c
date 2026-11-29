#include "operations.h"
#include <stdio.h>
#include <string.h>

/* ═══════════════════════════════════════════════════════════════════
 *  complete_afd — torna um AFD total adicionando um estado-trap
 *
 *  Um AFD parcial (função de transição não-total) causa problemas em
 *  operações como complemento e produto: palavras que ficam "presas"
 *  em transições faltantes são rejeitadas em vez de seguirem para um
 *  estado morto. Esta função retorna uma cópia com um estado-trap
 *  que absorve todas as transições faltantes.
 * ═══════════════════════════════════════════════════════════════════ */

static AF *complete_afd(const AF *afd) {
    if (!afd || afd->type != AF_TYPE_AFD) return NULL;

    /* Detecta se precisa de estado trap */
    bool needs_trap = false;
    for (int s = 0; s < afd->num_states && !needs_trap; s++) {
        for (int a = 0; a < afd->num_symbols; a++) {
            if (stateset_is_empty(afd->transitions[s][a])) {
                needs_trap = true;
                break;
            }
        }
    }

    if (!needs_trap) return af_clone(afd);

    int new_n = afd->num_states + 1;
    int trap  = afd->num_states;

    AF *result = af_create(AF_TYPE_AFD, new_n, afd->num_symbols, afd->symbols);

    /* Iniciais */
    for (int s = 0; s < afd->num_states; s++) {
        if (stateset_contains(afd->initial_states, s)) {
            stateset_add(result->initial_states, s);
        }
    }

    /* Finais (trap nunca é final) */
    for (int s = 0; s < afd->num_states; s++) {
        result->is_final[s] = afd->is_final[s];
    }

    /* Transições: copia as existentes e redireciona ausentes para trap */
    for (int s = 0; s < afd->num_states; s++) {
        for (int a = 0; a < afd->num_symbols; a++) {
            StateSet *dest = afd->transitions[s][a];
            if (stateset_is_empty(dest)) {
                af_add_transition(result, s, a, trap);
            } else {
                int d = stateset_first(dest);
                af_add_transition(result, s, a, d);
            }
        }
    }

    /* Trap: loop em si mesmo para todo símbolo */
    for (int a = 0; a < afd->num_symbols; a++) {
        af_add_transition(result, trap, a, trap);
    }

    return result;
}

/* ═══════════════════════════════════════════════════════════════════
 *  Req 9: Complemento de AFD
 *  Completa o AFD (adiciona trap se necessário) e inverte finais ↔ não-finais
 * ═══════════════════════════════════════════════════════════════════ */

AF *af_complement(const AF *afd) {
    if (!afd || afd->type != AF_TYPE_AFD) return NULL;

    AF *result = complete_afd(afd);
    if (!result) return NULL;

    for (int s = 0; s < result->num_states; s++) {
        result->is_final[s] = !result->is_final[s];
    }

    return result;
}

/* ═══════════════════════════════════════════════════════════════════
 *  Autômato produto (núcleo compartilhado para união/interseção)
 *
 *  Estado (i,j) no produto → índice i * n2 + j
 *  accept_mode:
 *    'U' = união       → F1 ou F2
 *    'I' = interseção  → F1 e F2
 * ═══════════════════════════════════════════════════════════════════ */

/* Unifica dois alfabetos. Retorna novo num_symbols e preenche merged[].
 * idx1[i] e idx2[i] mapeiam merged[i] → índice no original (-1 se ausente) */
static int merge_alphabets(const AF *a1, const AF *a2,
                           char ***merged, int **idx1, int **idx2) {
    int cap = a1->num_symbols + a2->num_symbols;
    *merged = calloc(cap, sizeof(char *));
    *idx1   = calloc(cap, sizeof(int));
    *idx2   = calloc(cap, sizeof(int));

    int count = 0;

    /* Adiciona todos de a1 */
    for (int i = 0; i < a1->num_symbols; i++) {
        (*merged)[count] = strdup(a1->symbols[i]);
        (*idx1)[count] = i;
        (*idx2)[count] = af_symbol_index(a2, a1->symbols[i]);
        count++;
    }

    /* Adiciona de a2 os que não existem em a1 */
    for (int j = 0; j < a2->num_symbols; j++) {
        if (af_symbol_index(a1, a2->symbols[j]) < 0) {
            (*merged)[count] = strdup(a2->symbols[j]);
            (*idx1)[count] = -1;
            (*idx2)[count] = j;
            count++;
        }
    }

    return count;
}

/* Dado um AFD e um símbolo (índice na tabela original, ou -1 se ausente),
 * retorna o estado destino de `s` lendo esse símbolo, ou -1 se não há
 * transição (estado "morto"). */
static int afd_step(const AF *afd, int s, int sym_idx) {
    if (sym_idx < 0) return -1;
    if (s < 0 || s >= afd->num_states) return -1;
    StateSet *dest = afd->transitions[s][sym_idx];
    if (stateset_is_empty(dest)) return -1;
    return stateset_first(dest);
}

static AF *product_automaton(const AF *afd1, const AF *afd2, char mode) {
    if (!afd1 || !afd2) return NULL;
    if (afd1->type != AF_TYPE_AFD || afd2->type != AF_TYPE_AFD) return NULL;

    /* Adicionamos um estado-trap implícito em cada AFD para absorver
     * transições faltantes (AFD parcial ou símbolo fora do alfabeto do AFD).
     * O trap de A1 tem índice n1-1, o de A2 tem índice n2-1.
     * Depois construímos apenas os estados ALCANÇÁVEIS a partir do inicial,
     * eliminando a explosão combinatória de pares não-reachable. */
    int n1 = afd1->num_states + 1;
    int n2 = afd2->num_states + 1;
    int trap1 = afd1->num_states;
    int trap2 = afd2->num_states;

    /* Unifica alfabetos */
    char **merged_syms;
    int *idx1, *idx2;
    int merged_count = merge_alphabets(afd1, afd2, &merged_syms, &idx1, &idx2);

    /* BFS no produto para descobrir só os estados alcançáveis.
     * mapping[pair] = novo índice; pair = s1 * n2 + s2 */
    int total_pairs = n1 * n2;
    int *mapping = malloc(total_pairs * sizeof(int));
    for (int i = 0; i < total_pairs; i++) mapping[i] = -1;

    int *queue = malloc(total_pairs * sizeof(int));
    int qhead = 0, qtail = 0;

    int i1 = stateset_first(afd1->initial_states);
    int i2 = stateset_first(afd2->initial_states);
    int start = i1 * n2 + i2;
    mapping[start] = 0;
    queue[qtail++] = start;
    int num_new = 1;

    while (qhead < qtail) {
        int cur = queue[qhead++];
        int s1 = cur / n2;
        int s2 = cur % n2;
        for (int a = 0; a < merged_count; a++) {
            int d1 = (s1 == trap1) ? trap1 : afd_step(afd1, s1, idx1[a]);
            int d2 = (s2 == trap2) ? trap2 : afd_step(afd2, s2, idx2[a]);
            if (d1 < 0) d1 = trap1;
            if (d2 < 0) d2 = trap2;
            int next = d1 * n2 + d2;
            if (mapping[next] < 0) {
                mapping[next] = num_new++;
                queue[qtail++] = next;
            }
        }
    }

    AF *prod = af_create(AF_TYPE_AFD, num_new, merged_count, merged_syms);

    /* Estado inicial = índice 0 (primeiro descoberto) */
    stateset_add(prod->initial_states, mapping[start]);

    /* Preenche finais e transições só para pares alcançáveis */
    for (int p = 0; p < total_pairs; p++) {
        int new_idx = mapping[p];
        if (new_idx < 0) continue;
        int s1 = p / n2;
        int s2 = p % n2;

        bool f1 = (s1 != trap1) && afd1->is_final[s1];
        bool f2 = (s2 != trap2) && afd2->is_final[s2];
        bool accept;
        switch (mode) {
            case 'U': accept = f1 || f2;  break;
            case 'I': accept = f1 && f2;  break;
            case 'D': accept = f1 && !f2; break;
            default:  accept = false;     break;
        }
        prod->is_final[new_idx] = accept;

        for (int a = 0; a < merged_count; a++) {
            int d1 = (s1 == trap1) ? trap1 : afd_step(afd1, s1, idx1[a]);
            int d2 = (s2 == trap2) ? trap2 : afd_step(afd2, s2, idx2[a]);
            if (d1 < 0) d1 = trap1;
            if (d2 < 0) d2 = trap2;
            int dest_pair = d1 * n2 + d2;
            af_add_transition(prod, new_idx, a, mapping[dest_pair]);
        }
    }

    /* Cleanup */
    free(mapping);
    free(queue);
    for (int i = 0; i < merged_count; i++) free(merged_syms[i]);
    free(merged_syms);
    free(idx1);
    free(idx2);

    return prod;
}

/* ═══════════════════════════════════════════════════════════════════
 *  Req 6: União
 * ═══════════════════════════════════════════════════════════════════ */
AF *af_union(const AF *afd1, const AF *afd2) {
    return product_automaton(afd1, afd2, 'U');
}

/* ═══════════════════════════════════════════════════════════════════
 *  Req 7: Interseção
 * ═══════════════════════════════════════════════════════════════════ */
AF *af_intersection(const AF *afd1, const AF *afd2) {
    return product_automaton(afd1, afd2, 'I');
}

/* ═══════════════════════════════════════════════════════════════════
 *  Req 8: Subtração  L(A) - L(B)
 *
 *  Implementada diretamente via produto no modo diferença (f1 && !f2).
 *  Essa forma é correta mesmo quando os alfabetos diferem: símbolos
 *  fora do alfabeto de B levam B ao estado trap (não-final), portanto
 *  !f2 = true e a aceitação depende apenas de A.
 * ═══════════════════════════════════════════════════════════════════ */
AF *af_subtraction(const AF *afd1, const AF *afd2) {
    return product_automaton(afd1, afd2, 'D');
}
