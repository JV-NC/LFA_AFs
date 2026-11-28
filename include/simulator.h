#ifndef SIMULATOR_H
#define SIMULATOR_H

#include "af.h"
#include <stdbool.h>

/* Simula uma palavra no autômato. Retorna true se aceita. */
bool simulate_word(const AF *af, const char *word);

/* Modo interativo: lê palavras do terminal até EOF ou "sair" */
void simulate_from_terminal(const AF *af);

/* Modo arquivo: lê palavras de um .txt (uma por linha) */
void simulate_from_file(const AF *af, const char *filepath);

#endif /* SIMULATOR_H */
