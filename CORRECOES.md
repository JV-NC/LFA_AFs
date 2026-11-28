# Correções Aplicadas — LFA

Data: 2026-11-26

Documento descreve os problemas identificados durante o teste do programa
`lfa` e as correções aplicadas ao código-fonte.

## Resumo

Foram identificados **3 problemas** no projeto:

| # | Severidade | Módulo | Problema |
|---|------------|--------|----------|
| 1 | **Bug funcional** | `src/operations.c` — `af_complement` | Complemento incorreto em AFD parcial |
| 2 | **Bug funcional** | `src/operations.c` — `product_automaton` | União/interseção/subtração incorretas com AFD parcial ou alfabetos distintos |
| 3 | Warning de compilação | `src/main.c` | `-Wempty-body` em laço `while` sem corpo |

Após as correções o programa compila sem warnings (`-Wall -Wextra`) e
produz saídas corretas em todas as operações sobre os autômatos de teste
(`tests/input/`).

---

## Problema 1 — Complemento de AFD parcial

### Sintoma

Com o AFD parcial `tests/input/afd_parcial.json`
(Σ = {a}, único δ: q0 ─a→ q1, estado final q1 — portanto L = {a}),
o complemento esperado é Σ\* \ {a} = {ε, aa, aaa, ...}.

**Antes da correção:**

| Palavra | Esperado | Obtido |
|---------|----------|--------|
| `""`    | ACEITA   | ACEITA |
| `a`     | REJEITA  | REJEITA |
| `aa`    | ACEITA   | **REJEITA** |

### Causa

`af_complement` apenas invertia o vetor `is_final`. Em um AFD parcial,
as palavras que ficam sem transição definida param no estado atual e
o simulador retorna "rejeita" — isso é correto para o AFD original,
mas após inverter os finais essas palavras continuam rejeitadas, quando
deveriam ser aceitas pelo complemento.

### Correção

Antes de inverter os finais, o AFD é "completado": se existe alguma
transição ausente, é acrescentado um estado-trap que absorve todas as
transições faltantes e aponta para si mesmo em todo o alfabeto. Como
o trap nunca é final no AFD original, ele se torna final após a
inversão — exatamente o comportamento correto do complemento.

Nova função auxiliar (`static AF *complete_afd(const AF *)`) em
`src/operations.c`.

---

## Problema 2 — Produto (união / interseção / subtração)

### Sintoma

**União** de `afd_simples` (Σ={a,b}, termina em b) com `afd_parcial`
(Σ={a}, L={a}). Deveria aceitar `{a} ∪ {palavras terminando em b}`.

| Palavra | Esperado | Antes | Depois |
|---------|----------|-------|--------|
| `a`     | ACEITA   | ACEITA | ACEITA |
| `b`     | ACEITA   | **REJEITA** | ACEITA |
| `ab`    | ACEITA   | **REJEITA** | ACEITA |
| `ba`    | REJEITA  | REJEITA | REJEITA |

A **subtração** `L(afd_simples) − L(afd_parcial)` apresentava falha
análoga: `b`, `ab`, `bb`, `aab` eram rejeitadas quando deveriam ser
aceitas (nenhuma delas pertence a `{a}`).

### Causa

A função `product_automaton` construía o estado produto apenas quando
havia transições válidas em **ambos** os autômatos (`d1 >= 0 && d2 >= 0`).
Em dois cenários isso falha:

1. O AFD é parcial — falta transição `δ(s, a)` em algum estado.
2. Os alfabetos diferem — um símbolo do alfabeto unificado não
   existe no alfabeto de um dos AFDs (`idx1[a] = -1` ou `idx2[a] = -1`).

Em ambos os casos o produto ficava sem transição e a palavra era
rejeitada, mesmo que o outro AFD aceitasse.

Além disso, a subtração estava implementada como
`L1 ∩ complement(L2)`, mas o complemento é calculado sobre o alfabeto
**de L2 apenas**, não sobre o alfabeto unificado — isso propagava o
mesmo bug para a subtração.

### Correção

1. `product_automaton` agora adiciona um estado-trap implícito em cada
   AFD (índices `n1` e `n2`). Toda transição faltante — seja por AFD
   parcial, seja porque o símbolo não pertence ao alfabeto do AFD —
   leva ao trap correspondente. O trap nunca é final.

2. Nova função auxiliar `afd_step(afd, s, sym_idx)` que retorna o
   destino de `δ(s, a)` ou `-1` se não houver transição.

3. Adicionado o modo `'D'` (diferença) ao `product_automaton`, com
   critério de aceitação `f1 && !f2`. Isso é correto mesmo com
   alfabetos distintos: um símbolo fora de Σ₂ leva ao trap₂ (não-final),
   logo `!f2 = true`, e a aceitação depende apenas de A₁.

4. `af_subtraction` reescrita para chamar diretamente
   `product_automaton(afd1, afd2, 'D')`, eliminando a dependência de
   `af_complement` (cujo alfabeto limitado causava o bug).

Arquivos afetados: `src/operations.c`.

---

## Problema 3 — Warning de compilação

### Sintoma

```
src/main.c:202:69: warning: while loop has empty body [-Wempty-body]
```

### Causa

A linha agrupava a chamada `scanf`, a limpeza de buffer e o `break` em
uma única linha: `while (getchar() != '\n');` — o `;` imediatamente
após a condição deixa o corpo do laço vazio.

### Correção

Reformatado com corpo explícito `{ /* limpa buffer */ }` em duas ocorrências
no `case 5` do `main.c`. Compilação agora limpa com `-Wall -Wextra`.

---

## Como reproduzir os testes

```bash
cd /Users/joaomarcelolisboa/Documents/LFA
make clean && make

# Complemento (AFD parcial)
printf '0\ntests/input/afd_parcial.json\n9\n0\n5\n1\n1\n\na\naa\nsair\n99\n' | ./lfa

# União (alfabetos diferentes)
printf '0\ntests/input/afd_simples.json\n0\ntests/input/afd_parcial.json\n6\n0\n1\n5\n2\n1\n\nb\nab\nsair\n99\n' | ./lfa

# Subtração
printf '0\ntests/input/afd_simples.json\n0\ntests/input/afd_parcial.json\n8\n0\n1\n5\n2\n1\n\nb\nab\nsair\n99\n' | ./lfa
```

## Arquivos modificados

- `src/operations.c` — nova função `complete_afd`, nova função
  `afd_step`, `product_automaton` reescrita para usar traps implícitos,
  adicionado modo `'D'`, `af_complement` usa `complete_afd`,
  `af_subtraction` reescrita para usar o modo diferença.
- `src/main.c` — corrigido warning `-Wempty-body` (linha 202).
