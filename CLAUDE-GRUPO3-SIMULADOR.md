# CLAUDE.md — Grupo 3: Simulador e Interface Principal

## Visão Geral

Este grupo implementa o **simulador de palavras** (Requisito 5) e a **interface interativa do menu principal** (integração dos Requisitos 1–10 + Requisito 10 de exportação). Arquivos: `src/simulator.c` e `src/main.c`.

## Dependências

- **Grupo Base (Grupo 0)** — obrigatório antes de iniciar:
  - `include/af.h` → struct `AF`, `StateSet`, `AFType`, `LAMBDA_INDEX`
  - `src/af.c` → `stateset_*`, `af_create`, `af_free`, `af_symbol_index`
  - `include/af_io.h` / `src/af_io.c` → `af_load`, `af_save`, `af_print`
- **Para compilação completa do `main.c`:** precisa dos headers `conversions.h` e `operations.h` (Grupos 1 e 2), mas o simulador em si (`simulator.c`) é independente

## Arquivos do Grupo

| Arquivo               | Responsabilidade                                     |
|------------------------|------------------------------------------------------|
| `include/simulator.h`  | Declaração das 3 funções de simulação                |
| `src/simulator.c`      | Simulação de palavras (AFD, AFN, AFN-λ)              |
| `src/main.c`           | Menu interativo + banco de autômatos + integração    |

## Requisito 5 — Teste de Palavras

### Funções

#### `bool simulate_word(const AF *af, const char *word)`

Simula uma palavra no autômato e retorna `true` se aceita.

**Comportamento por tipo:**

| Tipo         | Estratégia                                                   |
|--------------|--------------------------------------------------------------|
| `AFD`        | Percurso determinístico: um estado ativo por vez             |
| `AFN`        | BFS sobre conjuntos de estados (`StateSet`)                  |
| `AFN-LAMBDA` | BFS com ε-closure aplicado a cada passo                      |

**Algoritmo AFD:**
1. Começa no estado inicial (único)
2. Para cada símbolo da palavra, segue a transição determinística
3. Se transição inexistente → rejeita
4. Aceita se estado final ao término

**Algoritmo AFN:**
1. Começa com o conjunto de estados iniciais
2. Para cada símbolo, computa `próximos = ⋃_{q∈atuais} δ(q, a)`
3. Aceita se algum estado em `próximos` é final ao término

**Algoritmo AFN-λ:**
1. Começa com ε-closure do conjunto de estados iniciais
2. Para cada símbolo: computa destinos e aplica ε-closure ao resultado
3. Aceita se algum estado no conjunto final é estado de aceitação

#### `void simulate_from_terminal(const AF *af)`

Modo interativo:
- Lê palavras do stdin uma por uma
- Exibe `ACEITA ✓` ou `REJEITA ✗` para cada
- Termina ao ler `"sair"` ou EOF
- Suporta palavra vazia (string vazia / enter direto)

#### `void simulate_from_file(const AF *af, const char *filepath)`

Modo arquivo:
- Lê um arquivo `.txt` com uma palavra por linha
- Exibe resultado para cada palavra
- Resumo ao final: `X/Y palavras aceitas`

### Formato do arquivo de palavras (`tests/words/*.txt`)

```
ab
aab
bab
aaab
ba
a
b
abab
```

Uma palavra por linha. Linha vazia = palavra vazia (ε).

## Requisito 10 — Exportação de Autômatos

Implementado por `af_save` (Grupo Base / `af_io.c`), integrado no menu como opção 10. Salva qualquer autômato no formato `.af` para reutilização.

## Interface Principal (`main.c`)

### Banco de Autômatos

```c
#define MAX_AFS 16
static AF   *automata[MAX_AFS];
static char  af_names[MAX_AFS][64];
static int   af_count = 0;
```

Armazena até 16 autômatos simultaneamente na sessão. Cada autômato tem um nome (definido pelo usuário ao carregar, ou gerado automaticamente nas conversões/operações).

### Funções Auxiliares

| Função         | Descrição                                                   |
|----------------|-------------------------------------------------------------|
| `store_af`     | Adiciona AF ao banco, exibe índice atribuído                |
| `list_afs`     | Lista todos os AFs carregados com tipo e número de estados  |
| `select_af`    | Exibe lista e pede ao usuário para selecionar por índice    |

### Menu — Mapeamento de Opções

| Opção | Requisito | Funcionalidade                        | Grupo |
|-------|-----------|---------------------------------------|-------|
| 0     | —         | Carregar AF de arquivo `.af`          | Base  |
| 1     | Req 1     | AFN multi-iniciais → AFN-λ            | G1    |
| 2     | Req 2     | AFN-λ → AFN                           | G1    |
| 3     | Req 3     | AFN → AFD                             | G1    |
| 4     | Req 4     | Minimizar AFD                         | G1    |
| 5     | Req 5     | Testar palavras (terminal/arquivo)    | G3    |
| 6     | Req 6     | União de AFDs                         | G2    |
| 7     | Req 7     | Interseção de AFDs                    | G2    |
| 8     | Req 8     | Subtração de AFDs                     | G2    |
| 9     | Req 9     | Complemento de AFD                    | G2    |
| 10    | Req 10    | Exportar AF para arquivo              | Base  |
| 11    | —         | Exibir AF (tabela de transições)      | Base  |
| 12    | —         | Listar AFs carregados                 | G3    |
| 99    | —         | Sair (libera memória)                 | G3    |

### Fluxo Típico de Uso

```
1. Carregar um AFN (opção 0)
2. Converter AFN → AFD (opção 3)
3. Minimizar AFD (opção 4)
4. Testar palavras no AFD minimizado (opção 5)
5. Exportar resultado (opção 10)
```

### Nomeação Automática de Resultados

As conversões e operações geram nomes compostos automaticamente:

| Operação        | Padrão do nome          | Exemplo            |
|-----------------|-------------------------|--------------------|
| AFN→AFN-λ       | `{nome}→AFNλ`           | `meu_afn→AFNλ`     |
| AFN-λ→AFN       | `{nome}→AFN`            | `teste→AFN`        |
| AFN→AFD         | `{nome}→AFD`            | `meu_afn→AFD`      |
| Minimização     | `{nome}-min`            | `meu_afd-min`      |
| União           | `{a}∪{b}`               | `A∪B`              |
| Interseção      | `{a}∩{b}`               | `A∩B`              |
| Subtração       | `{a}-{b}`               | `A-B`              |
| Complemento     | `compl({nome})`         | `compl(A)`         |

## Como Compilar e Testar

```bash
make clean && make
./lfa

# Teste completo do simulador:
# 1. Opção 0 → carregar tests/input/afn_ab.af (nome: "ab")
# 2. Opção 3 → converter para AFD
# 3. Opção 5 → modo 2 (arquivo) → tests/words/test_ab.txt
# Resultado esperado: ab ✓, aab ✓, bab ✓, aaab ✓, ba ✗, a ✗, b ✗, abab ✓
```

## Padrões de Código

- **Linguagem:** C puro (`-std=c11 -D_POSIX_C_SOURCE=200809L`)
- **Compilador flags:** `-Wall -Wextra`
- **I/O:** `fgets` + `sscanf` para entrada robusta, `scanf` com limpeza de buffer no menu
- **Limpeza:** `af_free` em todos os autômatos ao sair (opção 99)
- **Sem bibliotecas externas** — somente libc padrão

## Arquivos de Teste Disponíveis

| Arquivo                            | Conteúdo                                   |
|-------------------------------------|--------------------------------------------|
| `tests/input/afn_ab.af`            | AFN: aceita strings terminando em "ab"     |
| `tests/input/afn_lambda_test.af`   | AFN-λ: aceita "a" ou "b*" via ε-transições|
| `tests/input/afd_min_export.af`    | AFD minimizado exportado (3 estados)       |
| `tests/words/test_ab.txt`          | 8 palavras de teste para o AFN "ab"        |
