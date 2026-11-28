# CLAUDE.md — Grupo 2: Operações sobre Autômatos

## Visão Geral

Este grupo implementa as **4 operações algébricas sobre AFDs** (Requisitos 6–9 do trabalho de LFA). Todas as funções estão em `src/operations.c` com declarações em `include/operations.h`.

## Dependências

- **Grupo Base (Grupo 0)** — obrigatório antes de iniciar:
  - `include/af.h` → struct `AF`, `StateSet`, `AFType`
  - `src/af.c` → `af_create`, `af_free`, `af_clone`, `af_add_transition`, `af_symbol_index`, todas as `stateset_*`
- **Sem dependência** dos Grupos 1 e 3 (pode ser desenvolvido em paralelo)

## Arquivos do Grupo

| Arquivo               | Responsabilidade                                     |
|------------------------|------------------------------------------------------|
| `include/operations.h` | Declaração das 4 funções de operação                 |
| `src/operations.c`     | Implementação: complemento, união, interseção, subtração |

## Requisitos Implementados

### Req 9 — Complemento de AFD

**Função:** `AF *af_complement(const AF *afd)`

**Algoritmo:**
1. Clona o AFD original (`af_clone`)
2. Inverte os flags `is_final` de todos os estados: `is_final[i] = !is_final[i]`
3. Resultado continua sendo AFD

**Pré-condição:** O autômato de entrada deve ser AFD completo (todas as transições definidas). Se não for completo, o complemento pode aceitar palavras incorretamente.

### Req 6 — União de dois AFDs

**Função:** `AF *af_union(const AF *afd1, const AF *afd2)`

**Algoritmo (autômato produto):**
1. Mescla os alfabetos: `merge_alphabets(afd1, afd2)` → alfabeto unificado
2. Cria autômato produto com `n1 × n2` estados
3. Estado `(i, j)` → índice `i * n2 + j`
4. Transição: `δ((i,j), a) = (δ1(i,a), δ2(j,a))`
5. Estado `(i,j)` é final se `i ∈ F1` **OU** `j ∈ F2`
6. Estado inicial: `(q0_1, q0_2)`

### Req 7 — Interseção de dois AFDs

**Função:** `AF *af_intersection(const AF *afd1, const AF *afd2)`

**Algoritmo (autômato produto — mesmo core da união):**
1. Idêntico à união, exceto critério de aceitação
2. Estado `(i,j)` é final se `i ∈ F1` **E** `j ∈ F2`

### Req 8 — Subtração de dois AFDs

**Função:** `AF *af_subtraction(const AF *afd1, const AF *afd2)`

**Algoritmo:**
1. Computa `B' = af_complement(afd2)`
2. Resultado = `af_intersection(afd1, B')`
3. Libera B' após uso
4. Equivale a: `L(A) - L(B) = L(A) ∩ L(B̄)`

## Função Auxiliar Interna

### `merge_alphabets`

```c
static char **merge_alphabets(const AF *a, const AF *b, int *out_count)
```

- Faz a união dos alfabetos de dois autômatos
- Remove duplicatas
- Retorna array de strings com o alfabeto unificado e o tamanho em `*out_count`
- Usado internamente pelo autômato produto (união/interseção)

### `product_automaton`

```c
static AF *product_automaton(const AF *a, const AF *b, char mode)
```

- Core compartilhado entre `af_union` e `af_intersection`
- `mode = 'U'` → união (OR nos finais)
- `mode = 'I'` → interseção (AND nos finais)
- Mapeamento de símbolos: para cada símbolo do alfabeto unificado, busca o índice em cada autômato original. Se um autômato não possui aquele símbolo, transição vai para conjunto vazio (simula estado morto)

## Como Compilar e Testar

```bash
make clean && make
./lfa
# 1. Carregar dois AFDs (opção 0, duas vezes)
# 2. União (opção 6), Interseção (7), Subtração (8), Complemento (9)
# 3. Verificar resultado com Exibir (opção 11) e Testar palavras (opção 5)
```

**Teste sugerido:** Carregar o mesmo AFD duas vezes e verificar que `A ∪ A = A`, `A ∩ A = A`, `A - A = ∅`.

## Contrato das Funções

Todas as funções:
- Recebem `const AF *` (não modificam os originais)
- Retornam `AF *` novo alocado dinamicamente (caller deve chamar `af_free`)
- Retornam `NULL` em caso de erro
- **Pré-condição:** entradas devem ser AFD. Se receber AFN/AFN-λ, o comportamento é indefinido (converter antes usando Grupo 1)
- O resultado é sempre do tipo `AF_TYPE_AFD`

## Considerações Importantes

1. **Alfabetos diferentes:** A implementação suporta AFDs com alfabetos distintos via `merge_alphabets`. Símbolos que existem em um mas não no outro são tratados como transições para o estado morto implícito.

2. **Explosão de estados:** O autômato produto gera `n1 × n2` estados. Para autômatos grandes, considerar minimização posterior (`afd_minimize` do Grupo 1).

3. **Subtração é composição:** `af_subtraction` chama `af_complement` + `af_intersection`, então indiretamente depende que o complemento funcione corretamente.

## Padrões de Código

- **Linguagem:** C puro (`-std=c11 -D_POSIX_C_SOURCE=200809L`)
- **Compilador flags:** `-Wall -Wextra`
- **Alocação:** `calloc`/`malloc`. Liberar temporários (como B' na subtração) antes de retornar
- **Sem bibliotecas externas** — somente libc padrão
