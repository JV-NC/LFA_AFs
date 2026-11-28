#ifndef AF_H
#define AF_H

#include <stdbool.h>
#include <stdlib.h>

/* ── Tipo do autômato ───────────────────────────────────────────── */
typedef enum {
    AF_TYPE_AFD,
    AF_TYPE_AFN,
    AF_TYPE_AFN_LAMBDA
} AFType;

/* ── Conjunto de estados (bitset dinâmico) ──────────────────────── */
typedef struct {
    int  capacity;   /* número máximo de estados que cabe           */
    int  count;      /* quantos estão ativos                        */
    bool *bits;      /* bits[i] == true  ⇒  estado i pertence       */
} StateSet;

StateSet *stateset_create(int capacity);
void      stateset_free(StateSet *ss);
StateSet *stateset_clone(const StateSet *ss);
void      stateset_add(StateSet *ss, int state);
void      stateset_remove(StateSet *ss, int state);
bool      stateset_contains(const StateSet *ss, int state);
bool      stateset_equals(const StateSet *a, const StateSet *b);
void      stateset_union_inplace(StateSet *dest, const StateSet *src);
bool      stateset_is_empty(const StateSet *ss);
int       stateset_first(const StateSet *ss);

/* ── Transição ──────────────────────────────────────────────────── */
/*  transitions[state][symbol] → StateSet*                           */
/*  Para AFN-λ, symbol_count inclui λ como último índice (== num_symbols) */

/* ── Autômato Finito ────────────────────────────────────────────── */
typedef struct {
    AFType   type;

    int      num_states;       /* |Q|                                */
    int      num_symbols;      /* |Σ| (sem contar λ)                */
    char   **symbols;          /* symbols[0..num_symbols-1]          */

    StateSet *initial_states;  /* conjunto de estados iniciais       */
    bool     *is_final;        /* is_final[i] == true ⇒ i ∈ F       */

    /*  transitions[s][a] = StateSet*
     *  s ∈ [0, num_states)
     *  a ∈ [0, num_symbols)  para AFD/AFN
     *  a ∈ [0, num_symbols]  para AFN-λ  (último = λ)              */
    StateSet ***transitions;
    int      trans_cols;       /* colunas alocadas por estado        */
} AF;

/* ── Ciclo de vida ──────────────────────────────────────────────── */
AF  *af_create(AFType type, int num_states, int num_symbols, char **symbols);
void af_free(AF *af);
AF  *af_clone(const AF *af);

/* ── Helpers de transição ───────────────────────────────────────── */
void af_add_transition(AF *af, int from, int symbol_idx, int to);
int  af_symbol_index(const AF *af, const char *sym);

/* ── Constante simbólica para λ ─────────────────────────────────── */
#define LAMBDA_SYMBOL "λ"
#define LAMBDA_INDEX(af) ((af)->num_symbols)   /* coluna extra */

#endif /* AF_H */
