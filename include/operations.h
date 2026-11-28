#ifndef OPERATIONS_H
#define OPERATIONS_H

#include "af.h"

/* Req 9: Complemento de AFD (inverte estados finais) */
AF *af_complement(const AF *afd);

/* Req 6: União de dois AFDs (autômato produto) */
AF *af_union(const AF *afd1, const AF *afd2);

/* Req 7: Interseção de dois AFDs (autômato produto) */
AF *af_intersection(const AF *afd1, const AF *afd2);

/* Req 8: Subtração de dois AFDs: L(A) - L(B) = L(A) ∩ L(complemento(B)) */
AF *af_subtraction(const AF *afd1, const AF *afd2);

#endif /* OPERATIONS_H */
