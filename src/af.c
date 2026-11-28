#include "af.h"
#include <stdio.h>
#include <string.h>

/* ═══════════════════════════════════════════════════════════════════
 *  StateSet
 * ═══════════════════════════════════════════════════════════════════ */

StateSet *stateset_create(int capacity) {
    StateSet *ss = calloc(1, sizeof(StateSet));
    if (!ss) return NULL;
    ss->capacity = capacity;
    ss->count    = 0;
    ss->bits     = calloc(capacity, sizeof(bool));
    return ss;
}

void stateset_free(StateSet *ss) {
    if (!ss) return;
    free(ss->bits);
    free(ss);
}

StateSet *stateset_clone(const StateSet *ss) {
    if (!ss) return NULL;
    StateSet *clone = stateset_create(ss->capacity);
    clone->count = ss->count;
    memcpy(clone->bits, ss->bits, ss->capacity * sizeof(bool));
    return clone;
}

void stateset_add(StateSet *ss, int state) {
    if (state < 0 || state >= ss->capacity) return;
    if (!ss->bits[state]) {
        ss->bits[state] = true;
        ss->count++;
    }
}

void stateset_remove(StateSet *ss, int state) {
    if (state < 0 || state >= ss->capacity) return;
    if (ss->bits[state]) {
        ss->bits[state] = false;
        ss->count--;
    }
}

bool stateset_contains(const StateSet *ss, int state) {
    if (state < 0 || state >= ss->capacity) return false;
    return ss->bits[state];
}

bool stateset_equals(const StateSet *a, const StateSet *b) {
    if (a->capacity != b->capacity) return false;
    for (int i = 0; i < a->capacity; i++) {
        if (a->bits[i] != b->bits[i]) return false;
    }
    return true;
}

void stateset_union_inplace(StateSet *dest, const StateSet *src) {
    int cap = dest->capacity < src->capacity ? dest->capacity : src->capacity;
    for (int i = 0; i < cap; i++) {
        if (src->bits[i] && !dest->bits[i]) {
            dest->bits[i] = true;
            dest->count++;
        }
    }
}

bool stateset_is_empty(const StateSet *ss) {
    return ss->count == 0;
}

int stateset_first(const StateSet *ss) {
    for (int i = 0; i < ss->capacity; i++) {
        if (ss->bits[i]) return i;
    }
    return -1;
}

/* ═══════════════════════════════════════════════════════════════════
 *  AF — Ciclo de vida
 * ═══════════════════════════════════════════════════════════════════ */

AF *af_create(AFType type, int num_states, int num_symbols, char **symbols) {
    AF *af = calloc(1, sizeof(AF));
    if (!af) return NULL;

    af->type        = type;
    af->num_states  = num_states;
    af->num_symbols = num_symbols;

    /* Copia alfabeto */
    af->symbols = calloc(num_symbols, sizeof(char *));
    for (int i = 0; i < num_symbols; i++) {
        af->symbols[i] = strdup(symbols[i]);
    }

    /* Estado inicial e finais */
    af->initial_states = stateset_create(num_states);
    af->is_final       = calloc(num_states, sizeof(bool));

    /* Tabela de transições */
    af->trans_cols = (type == AF_TYPE_AFN_LAMBDA) ? num_symbols + 1 : num_symbols;

    af->transitions = calloc(num_states, sizeof(StateSet **));
    for (int s = 0; s < num_states; s++) {
        af->transitions[s] = calloc(af->trans_cols, sizeof(StateSet *));
        for (int a = 0; a < af->trans_cols; a++) {
            af->transitions[s][a] = stateset_create(num_states);
        }
    }

    return af;
}

void af_free(AF *af) {
    if (!af) return;

    for (int i = 0; i < af->num_symbols; i++) {
        free(af->symbols[i]);
    }
    free(af->symbols);

    stateset_free(af->initial_states);
    free(af->is_final);

    for (int s = 0; s < af->num_states; s++) {
        for (int a = 0; a < af->trans_cols; a++) {
            stateset_free(af->transitions[s][a]);
        }
        free(af->transitions[s]);
    }
    free(af->transitions);

    free(af);
}

AF *af_clone(const AF *af) {
    if (!af) return NULL;

    AF *clone = af_create(af->type, af->num_states, af->num_symbols, af->symbols);

    /* Estado inicial */
    stateset_free(clone->initial_states);
    clone->initial_states = stateset_clone(af->initial_states);

    /* Finais */
    memcpy(clone->is_final, af->is_final, af->num_states * sizeof(bool));

    /* Transições */
    for (int s = 0; s < af->num_states; s++) {
        for (int a = 0; a < af->trans_cols; a++) {
            stateset_free(clone->transitions[s][a]);
            clone->transitions[s][a] = stateset_clone(af->transitions[s][a]);
        }
    }

    return clone;
}

/* ═══════════════════════════════════════════════════════════════════
 *  AF — Helpers
 * ═══════════════════════════════════════════════════════════════════ */

void af_add_transition(AF *af, int from, int symbol_idx, int to) {
    if (from < 0 || from >= af->num_states) return;
    if (to   < 0 || to   >= af->num_states) return;
    if (symbol_idx < 0 || symbol_idx >= af->trans_cols) return;
    stateset_add(af->transitions[from][symbol_idx], to);
}

int af_symbol_index(const AF *af, const char *sym) {
    if (strcmp(sym, "lambda") == 0 || strcmp(sym, LAMBDA_SYMBOL) == 0) {
        if (af->type == AF_TYPE_AFN_LAMBDA) {
            return LAMBDA_INDEX(af);
        }
        return -1;
    }
    for (int i = 0; i < af->num_symbols; i++) {
        if (strcmp(af->symbols[i], sym) == 0) return i;
    }
    return -1;
}
