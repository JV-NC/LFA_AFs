#ifndef AF_JSON_H
#define AF_JSON_H

#include "af.h"

/*  Carrega todos os autômatos de um arquivo JSON.
 *  Retorna array de AF*, nomes em *out_names, quantidade em *out_count.
 *  Caller deve liberar cada AF com af_free, cada nome com free,
 *  e os arrays com free. */
AF **af_load_json(const char *filepath, char ***out_names, int *out_count);

/*  Salva um ou mais autômatos em formato JSON.
 *  names[i] é usado como "descricao" de cada autômato.
 *  Chaves: "automato1", "automato2", ... */
int af_save_json(AF **afs, const char **names, int count, const char *filepath);

#endif /* AF_JSON_H */
