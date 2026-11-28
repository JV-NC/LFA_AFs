#ifndef CONVERSIONS_H
#define CONVERSIONS_H

#include "af.h"

/* Req 1: AFN com múltiplos estados iniciais → AFN-λ (estado inicial único) */
AF *afn_multi_to_afn_lambda(const AF *src);

/* Req 2: AFN-λ → AFN (remoção de ε-transições via ε-closure) */
AF *afn_lambda_to_afn(const AF *src);

/* Req 3: AFN → AFD (construção de subconjuntos) */
AF *afn_to_afd(const AF *src);

/* Req 4: Minimizar AFD (algoritmo de Hopcroft / tabela) */
AF *afd_minimize(const AF *src);

#endif /* CONVERSIONS_H */
