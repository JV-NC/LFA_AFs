#ifndef AF_IO_H
#define AF_IO_H

#include "af.h"
#include <stdio.h>

/* ── Formato de arquivo (.af) ───────────────────────────────────── *
 *  Linha 1: tipo (AFD | AFN | AFN-LAMBDA)
 *  Linha 2: num_states
 *  Linha 3: símbolos separados por espaço (ex.: a b c)
 *  Linha 4: estados iniciais separados por espaço
 *  Linha 5: estados finais separados por espaço
 *  Restante: transições  "origem simbolo destino"
 *            (para λ, usar "lambda" como símbolo)
 * ─────────────────────────────────────────────────────────────────── */

/* Carrega AF a partir de um arquivo .af */
AF *af_load(const char *filepath);

/* Salva AF em arquivo .af */
int af_save(const AF *af, const char *filepath);

/* Imprime AF formatado no stream (stdout, stderr, etc.) */
void af_print(const AF *af, FILE *out);

/* Imprime tabela de transições */
void af_print_table(const AF *af, FILE *out);

#endif /* AF_IO_H */
