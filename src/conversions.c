#include "conversions.h"
#include <stdio.h>
#include <string.h>

/* ═══════════════════════════════════════════════════════════════════
 *  Req 1: AFN múltiplos iniciais → AFN-λ (estado inicial único)
 *
 *  Cria um novo estado q_new como único inicial, com λ-transições
 *  para todos os antigos estados iniciais.
 * ═══════════════════════════════════════════════════════════════════ */

AF *afn_multi_to_afn_lambda(const AF *src) {
    if (!src) return NULL;

    int new_num_states = src->num_states + 1;
    int new_initial    = src->num_states;  /* último estado = novo inicial */

    AF *result = af_create(AF_TYPE_AFN_LAMBDA, new_num_states, src->num_symbols, src->symbols);

    /* Copia transições originais */
    for (int s = 0; s < src->num_states; s++) {
        for (int a = 0; a < src->trans_cols; a++) {
            /* Mapeia coluna: se src já era AFN-λ, copia direto; senão, só símbolos */
            int dest_col = a;
            if (src->type != AF_TYPE_AFN_LAMBDA && a >= src->num_symbols) continue;
            if (src->type == AF_TYPE_AFN_LAMBDA && a == LAMBDA_INDEX(src)) {
                dest_col = LAMBDA_INDEX(result);
            }
            for (int d = 0; d < src->num_states; d++) {
                if (stateset_contains(src->transitions[s][a], d)) {
                    af_add_transition(result, s, dest_col, d);
                }
            }
        }
    }

    /* Copia estados finais */
    for (int s = 0; s < src->num_states; s++) {
        result->is_final[s] = src->is_final[s];
    }

    /* Novo estado inicial com λ-transições para os antigos iniciais */
    stateset_add(result->initial_states, new_initial);
    for (int s = 0; s < src->num_states; s++) {
        if (stateset_contains(src->initial_states, s)) {
            af_add_transition(result, new_initial, LAMBDA_INDEX(result), s);
        }
    }

    return result;
}

/* ═══════════════════════════════════════════════════════════════════
 *  Req 2: AFN-λ → AFN  (remoção de ε-transições via ε-closure)
 * ═══════════════════════════════════════════════════════════════════ */

static StateSet *compute_epsilon_closure(const AF *af, int state) {
    StateSet *closure = stateset_create(af->num_states);
    stateset_add(closure, state);

    bool changed = true;
    int lambda_idx = LAMBDA_INDEX(af);

    while (changed) {
        changed = false;
        for (int s = 0; s < af->num_states; s++) {
            if (!stateset_contains(closure, s)) continue;
            StateSet *lam = af->transitions[s][lambda_idx];
            for (int d = 0; d < lam->capacity; d++) {
                if (stateset_contains(lam, d) && !stateset_contains(closure, d)) {
                    stateset_add(closure, d);
                    changed = true;
                }
            }
        }
    }
    return closure;
}

AF *afn_lambda_to_afn(const AF *src) {
    if (!src || src->type != AF_TYPE_AFN_LAMBDA) return NULL;

    AF *result = af_create(AF_TYPE_AFN, src->num_states, src->num_symbols, src->symbols);

    /* Pré-computa ε-closure de cada estado */
    StateSet **closures = calloc(src->num_states, sizeof(StateSet *));
    for (int s = 0; s < src->num_states; s++) {
        closures[s] = compute_epsilon_closure(src, s);
    }

    /* Estado inicial: ε-closure do(s) inicial(is) original(is) */
    for (int s = 0; s < src->num_states; s++) {
        if (stateset_contains(src->initial_states, s)) {
            stateset_union_inplace(result->initial_states, closures[s]);
        }
    }

    /* Transições: δ'(q, a) = ε-closure(δ(ε-closure(q), a)) */
    for (int s = 0; s < src->num_states; s++) {
        for (int a = 0; a < src->num_symbols; a++) {
            StateSet *reach = stateset_create(src->num_states);

            /* Para cada estado no ε-closure de s */
            for (int c = 0; c < src->num_states; c++) {
                if (!stateset_contains(closures[s], c)) continue;
                /* Transita por símbolo a */
                stateset_union_inplace(reach, src->transitions[c][a]);
            }

            /* ε-closure do resultado */
            StateSet *final_reach = stateset_create(src->num_states);
            for (int r = 0; r < src->num_states; r++) {
                if (stateset_contains(reach, r)) {
                    stateset_union_inplace(final_reach, closures[r]);
                }
            }

            /* Copia para result */
            for (int d = 0; d < src->num_states; d++) {
                if (stateset_contains(final_reach, d)) {
                    af_add_transition(result, s, a, d);
                }
            }

            stateset_free(reach);
            stateset_free(final_reach);
        }
    }

    /* Estados finais: q é final se ε-closure(q) contém algum final */
    for (int s = 0; s < src->num_states; s++) {
        for (int c = 0; c < src->num_states; c++) {
            if (stateset_contains(closures[s], c) && src->is_final[c]) {
                result->is_final[s] = true;
                break;
            }
        }
    }

    for (int s = 0; s < src->num_states; s++) stateset_free(closures[s]);
    free(closures);

    return result;
}

/* ═══════════════════════════════════════════════════════════════════
 *  Req 3: AFN → AFD  (construção de subconjuntos)
 * ═══════════════════════════════════════════════════════════════════ */

/* Mapa dinâmico de StateSet → índice do estado no AFD */
typedef struct {
    StateSet **sets;
    int count;
    int capacity;
} SubsetMap;

static SubsetMap *subsetmap_create(int cap) {
    SubsetMap *m = calloc(1, sizeof(SubsetMap));
    m->capacity = cap;
    m->sets = calloc(cap, sizeof(StateSet *));
    return m;
}

static void subsetmap_free(SubsetMap *m) {
    for (int i = 0; i < m->count; i++) stateset_free(m->sets[i]);
    free(m->sets);
    free(m);
}

static int subsetmap_find_or_add(SubsetMap *m, StateSet *ss) {
    for (int i = 0; i < m->count; i++) {
        if (stateset_equals(m->sets[i], ss)) return i;
    }
    /* Não encontrado: adiciona */
    if (m->count >= m->capacity) {
        m->capacity *= 2;
        m->sets = realloc(m->sets, m->capacity * sizeof(StateSet *));
    }
    m->sets[m->count] = stateset_clone(ss);
    return m->count++;
}

/* Fecha o conjunto pelas transições λ (só AFN-λ; nos demais não muda nada) */
static void lambda_close_set(const AF *af, StateSet *ss) {
    if (af->type != AF_TYPE_AFN_LAMBDA) return;
    for (int s = 0; s < af->num_states; s++) {
        if (!stateset_contains(ss, s)) continue;
        StateSet *c = compute_epsilon_closure(af, s);
        stateset_union_inplace(ss, c);
        stateset_free(c);
    }
}

AF *afn_to_afd(const AF *src) {
    if (!src) return NULL;

    SubsetMap *map = subsetmap_create(64);

    /* Estado inicial do AFD = fecho-λ dos estados iniciais */
    StateSet *init = stateset_clone(src->initial_states);
    lambda_close_set(src, init);
    subsetmap_find_or_add(map, init);
    stateset_free(init);

    /* BFS */
    int processed = 0;

    /* Transições temporárias: trans[afd_state][symbol] = afd_state destino */
    int trans_cap = 64;
    int **tmp_trans = calloc(trans_cap, sizeof(int *));
    for (int i = 0; i < trans_cap; i++) {
        tmp_trans[i] = calloc(src->num_symbols, sizeof(int));
        for (int a = 0; a < src->num_symbols; a++) tmp_trans[i][a] = -1;
    }

    while (processed < map->count) {
        int cur = processed++;
        StateSet *cur_set = map->sets[cur];

        /* Garante espaço */
        if (cur >= trans_cap) {
            int new_cap = trans_cap * 2;
            tmp_trans = realloc(tmp_trans, new_cap * sizeof(int *));
            for (int i = trans_cap; i < new_cap; i++) {
                tmp_trans[i] = calloc(src->num_symbols, sizeof(int));
                for (int a = 0; a < src->num_symbols; a++) tmp_trans[i][a] = -1;
            }
            trans_cap = new_cap;
        }

        for (int a = 0; a < src->num_symbols; a++) {
            StateSet *next = stateset_create(src->num_states);

            for (int s = 0; s < src->num_states; s++) {
                if (stateset_contains(cur_set, s)) {
                    stateset_union_inplace(next, src->transitions[s][a]);
                }
            }
            lambda_close_set(src, next);

            if (stateset_is_empty(next)) {
                stateset_free(next);
                tmp_trans[cur][a] = -1; /* estado morto, tratamos depois */
                continue;
            }

            int dest_idx = subsetmap_find_or_add(map, next);
            tmp_trans[cur][a] = dest_idx;
            stateset_free(next);
        }
    }

    /* Cria o AFD com o número correto de estados */
    int afd_states = map->count;
    AF *afd = af_create(AF_TYPE_AFD, afd_states, src->num_symbols, src->symbols);

    stateset_add(afd->initial_states, 0);

    /* Estados finais: subconjunto contém algum final do AFN? */
    for (int i = 0; i < afd_states; i++) {
        for (int s = 0; s < src->num_states; s++) {
            if (stateset_contains(map->sets[i], s) && src->is_final[s]) {
                afd->is_final[i] = true;
                break;
            }
        }
    }

    /* Transições */
    for (int i = 0; i < afd_states; i++) {
        for (int a = 0; a < src->num_symbols; a++) {
            if (tmp_trans[i][a] >= 0) {
                af_add_transition(afd, i, a, tmp_trans[i][a]);
            }
        }
    }

    /* Cleanup */
    for (int i = 0; i < trans_cap; i++) free(tmp_trans[i]);
    free(tmp_trans);
    subsetmap_free(map);

    return afd;
}

/* ═══════════════════════════════════════════════════════════════════
 *  Req 4: Minimizar AFD  (algoritmo de tabela / equivalência)
 * ═══════════════════════════════════════════════════════════════════ */

AF *afd_minimize(const AF *src) {
    if (!src || src->type != AF_TYPE_AFD) return NULL;

    int orig_init = stateset_first(src->initial_states);
    if (orig_init < 0) return NULL;

    int nsym = src->num_symbols;

    /* Passo 1: estados alcançáveis (BFS a partir do inicial) */
    int *map = malloc(src->num_states * sizeof(int));   /* src → índice novo */
    int *queue = malloc(src->num_states * sizeof(int)); /* índice novo → src */
    for (int s = 0; s < src->num_states; s++) map[s] = -1;

    int r = 0;
    map[orig_init] = r;
    queue[r++] = orig_init;
    for (int head = 0; head < r; head++) {
        int s = queue[head];
        for (int a = 0; a < nsym; a++) {
            int d = stateset_first(src->transitions[s][a]);
            if (d >= 0 && map[d] < 0) {
                map[d] = r;
                queue[r++] = d;
            }
        }
    }

    /* Passo 2: completa com estado poço (índice r); transição ausente vai para ele */
    int n = r + 1;
    int trap = r;
    int **delta = malloc(n * sizeof(int *));
    bool *final = calloc(n, sizeof(bool));
    for (int i = 0; i < n; i++) {
        delta[i] = malloc(nsym * sizeof(int));
        for (int a = 0; a < nsym; a++) {
            if (i == trap) { delta[i][a] = trap; continue; }
            int d = stateset_first(src->transitions[queue[i]][a]);
            delta[i][a] = (d >= 0) ? map[d] : trap;
        }
        final[i] = (i != trap) && src->is_final[queue[i]];
    }

    /* Passo 3: tabela de distinção */
    bool **dist = calloc(n, sizeof(bool *));
    for (int i = 0; i < n; i++) dist[i] = calloc(n, sizeof(bool));

    for (int i = 0; i < n; i++) {
        for (int j = i + 1; j < n; j++) {
            if (final[i] != final[j]) {
                dist[i][j] = true;
                dist[j][i] = true;
            }
        }
    }

    bool changed = true;
    while (changed) {
        changed = false;
        for (int i = 0; i < n; i++) {
            for (int j = i + 1; j < n; j++) {
                if (dist[i][j]) continue;
                for (int a = 0; a < nsym; a++) {
                    int di = delta[i][a];
                    int dj = delta[j][a];
                    if (di != dj && dist[di][dj]) {
                        dist[i][j] = true;
                        dist[j][i] = true;
                        changed = true;
                        break;
                    }
                }
            }
        }
    }

    /* Passo 4: agrupar estados equivalentes */
    int *group = malloc(n * sizeof(int));
    for (int i = 0; i < n; i++) group[i] = -1;

    int num_groups = 0;
    for (int i = 0; i < n; i++) {
        if (group[i] >= 0) continue;
        group[i] = num_groups;
        for (int j = i + 1; j < n; j++) {
            if (!dist[i][j]) group[j] = num_groups;
        }
        num_groups++;
    }

    /* Descarta o grupo do poço, a menos que contenha o inicial */
    int trap_group = (group[trap] == group[0]) ? -1 : group[trap];
    int *out_idx = malloc(num_groups * sizeof(int));
    int out_n = 0;
    for (int g = 0; g < num_groups; g++) {
        out_idx[g] = (g == trap_group) ? -1 : out_n++;
    }

    /* Passo 5: construir AFD minimizado */
    AF *min = af_create(AF_TYPE_AFD, out_n, nsym, src->symbols);
    stateset_add(min->initial_states, out_idx[group[0]]);

    bool *done = calloc(num_groups, sizeof(bool));
    for (int i = 0; i < n; i++) {
        int g = group[i];
        if (out_idx[g] < 0 || done[g]) continue;
        done[g] = true;
        min->is_final[out_idx[g]] = final[i];
        for (int a = 0; a < nsym; a++) {
            int dg = out_idx[group[delta[i][a]]];
            if (dg >= 0) af_add_transition(min, out_idx[g], a, dg);
        }
    }

    /* Cleanup */
    for (int i = 0; i < n; i++) { free(dist[i]); free(delta[i]); }
    free(dist);
    free(delta);
    free(final);
    free(group);
    free(out_idx);
    free(done);
    free(map);
    free(queue);

    return min;
}
