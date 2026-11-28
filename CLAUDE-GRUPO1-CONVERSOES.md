# CLAUDE.md — Grupo 1: Conversões de Autômatos

## Visão Geral

Este grupo implementa as **4 conversões entre tipos de autômatos finitos** (Requisitos 1–4 do trabalho de LFA). Todas as funções estão em `src/conversions.c` com declarações em `include/conversions.h`.

## Dependências

- **Grupo Base (Grupo 0)** — obrigatório antes de iniciar:
  - `include/af.h` → struct `AF`, `StateSet`, `AFType`, macros `LAMBDA_INDEX`
  - `src/af.c` → funções `af_create`, `af_free`, `af_clone`, `af_add_transition`, `af_symbol_index`, todas as `stateset_*`
  - `include/af_io.h` / `src/af_io.c` → `af_load`, `af_save`, `af_print`, `af_print_table`
- **Sem dependência** dos Grupos 2 e 3 (pode ser desenvolvido em paralelo)

## Arquivos do Grupo

| Arquivo               | Responsabilidade                                     |
|------------------------|------------------------------------------------------|
| `include/conversions.h`| Declaração das 4 funções de conversão                |
| `src/conversions.c`    | Implementação completa dos 4 algoritmos              |

## Requisitos Implementados

### Req 1 — AFN com múltiplos estados iniciais → AFN-λ

**Função:** `AF *afn_multi_to_afn_lambda(const AF *src)`

**Algoritmo:**
1. Cria novo autômato com `num_states + 1` estados (novo estado q_novo = último índice)
2. Tipo do resultado: `AF_TYPE_AFN_LAMBDA`
3. Copia todas as transições do autômato original
4. Adiciona λ-transições de q_novo para cada estado inicial original
5. Define q_novo como único estado inicial
6. Mantém os mesmos estados finais

**Estrutura de dados chave:**
- `LAMBDA_INDEX(af)` = `af->num_symbols` → coluna extra na tabela de transições para λ

### Req 2 — AFN-λ → AFN (remoção de ε-transições)

**Função:** `AF *afn_lambda_to_afn(const AF *src)`

**Algoritmo:**
1. Computa ε-closure de cada estado (ponto fixo iterativo)
2. Para cada estado q e símbolo a: `δ'(q, a) = ε-closure(δ(ε-closure(q), a))`
3. Estado q é final se ε-closure(q) contém algum estado final original
4. Estados iniciais = ε-closure dos estados iniciais originais
5. Resultado é do tipo `AF_TYPE_AFN`

**Função auxiliar interna:**
- `epsilon_closure(AF *af, StateSet *states)` → retorna ε-closure de um conjunto de estados

### Req 3 — AFN → AFD (construção de subconjuntos)

**Função:** `AF *afn_to_afd(const AF *src)`

**Algoritmo (subset construction):**
1. Estado inicial do AFD = conjunto dos estados iniciais do AFN
2. Usa BFS: para cada subconjunto S e símbolo a, computa `S' = ⋃_{q∈S} δ(q, a)`
3. Se S' é novo, adiciona à fila
4. Um subconjunto é final se contém ao menos um estado final do AFN

**Estrutura de dados interna:**
- `SubsetMap` → array dinâmico de `StateSet*` que mapeia subconjuntos para índices de estado do AFD
- `find_or_add(map, subset)` → retorna índice existente ou adiciona novo

### Req 4 — Minimizar AFD (table-filling)

**Função:** `AF *afd_minimize(const AF *src)`

**Algoritmo (table-filling / marking):**
1. Marca pares (p, q) onde p é final e q não (ou vice-versa) como distinguíveis
2. Itera: marca (p, q) se existe símbolo a onde (δ(p,a), δ(q,a)) já está marcado
3. Repete até convergência (nenhuma nova marcação)
4. Agrupa estados equivalentes (não marcados) em classes
5. Constrói AFD com uma estado por classe de equivalência
6. Remove estados inalcançáveis (BFS a partir do estado inicial)

## Como Compilar e Testar

```bash
make clean && make
# Teste conversão AFN → AFD:
./lfa
# Menu: 0 (carregar tests/input/afn_ab.af) → 3 (AFN→AFD) → 4 (minimizar) → 11 (exibir)

# Teste pipeline completo AFN-λ:
# Menu: 0 (carregar tests/input/afn_lambda_test.af) → 2 (AFN-λ→AFN) → 3 (AFN→AFD)
```

## Formato do Arquivo .af

```
AFN-LAMBDA        # tipo: AFD | AFN | AFN-LAMBDA
4                  # número de estados (q0..q3)
a b                # alfabeto (separado por espaços)
0                  # estados iniciais (separados por espaços)
2 3                # estados finais
0 lambda 1         # transições: origem símbolo destino
0 lambda 3         # usar "lambda" para ε-transições
1 a 2
3 b 3
```

## Contrato das Funções

Todas as funções:
- Recebem `const AF *src` (não modificam o original)
- Retornam `AF *` novo alocado dinamicamente (caller deve chamar `af_free`)
- Retornam `NULL` em caso de erro (tipo incompatível, falha de alocação)
- Usam a API de `StateSet` para manipulação de conjuntos de estados

## Padrões de Código

- **Linguagem:** C puro (`-std=c11 -D_POSIX_C_SOURCE=200809L`)
- **Compilador flags:** `-Wall -Wextra`
- **Alocação:** `calloc`/`malloc` com verificação. Liberar com `af_free` / `stateset_free`
- **Sem bibliotecas externas** — somente libc padrão
