# MODIFICAÇÕES — Integração Core C ↔ GUI Python

Data: 2026-11-27

## Diagnóstico

Ao observar o sistema como um todo, encontrei:

- O **core algorítmico em C** (`src/*.c` + `include/*.h`) estava completo e
  funcional, com suporte a JSON via `src/af_json.c`, mas tinha apenas um
  entry-point interativo (`src/main.c` → binário `./lfa`).
- A **GUI em Python** (`src/gui/`) estava construída (CustomTkinter + Graphviz),
  mas seu `bridge.py` chamava um binário `bin/lfa_core` que **não existia** —
  a chamada era um stub (subprocess comentado).
- Os arquivos em `src/c/` (previstos no plano arquitetural) estavam **vazios**;
  o core "oficial" já estava em `src/`, com API compatível via `af_json.h`.

Portanto: faltava o **entry-point CLI em C que a GUI espera** e a **ativação
real** do subprocess.

## O que foi feito

### 1. Novo entry-point CLI — `src/lfa_core.c`

Implementa o contrato exato de flags que a GUI (`bridge.py`) já dispara:

| Flag                        | Operação                       | Função do core                |
|-----------------------------|--------------------------------|-------------------------------|
| `--remover-mult-iniciais`   | AFN multi → AFN-λ              | `afn_multi_to_afn_lambda`     |
| `--remover-lambda`          | AFN-λ → AFN                    | `afn_lambda_to_afn`           |
| `--determinizar`            | AFN → AFD                      | `afn_to_afd`                  |
| `--minimizar`               | Minimização de AFD             | `afd_minimize`                |
| `--complemento`             | Complemento (com trap)         | `af_complement`               |
| `--uniao`                   | A ∪ B                          | `af_union`                    |
| `--intersecao`              | A ∩ B                          | `af_intersection`             |
| `--subtracao`               | A − B                          | `af_subtraction`              |
| `--testar-palavra <w>`      | stdout: `ACEITA` / `REJEITADA` | `simulate_word`               |
| `--testar-lote <lote.txt>`  | Relatório texto em `-o`        | `simulate_word` linha a linha |

Operações binárias (`--uniao`, `--intersecao`, `--subtracao`) usam
`automato1` e `automato2` do mesmo arquivo JSON de entrada.

Palavra vazia aceita as formas: `""`, `"&"`, `"lambda"`, `"λ"`.

### 2. Makefile — dois binários

Agora produz:

- `./lfa` → CLI interativo antigo (backend `.af`)
- `bin/lfa_core` → CLI JSON-based consumido pela GUI

Comandos úteis:

```bash
make                # compila ambos
make run / make gui # compila lfa_core e abre a GUI
make gui-deps       # instala requirements.txt
make clean
```

Ambos partilham os mesmos `*.o` comuns (tudo em `src/*.c` menos os dois
entry-points) — compilação única, sem duplicação de código.

### 3. `src/af_json.c` — lambda mais tolerante

- **Leitura:** aceita `"lambda"`, `"λ"`, `"&"` e string vazia `""` como
  transição-λ (helper `is_lambda_symbol`).
- **Escrita:** padroniza para `"&"` no JSON de saída (conforme spec do plano).

### 4. `src/gui/bridge.py` — subprocess real

- Descomentado o `subprocess.run()` (antes era stub).
- Mantém fallback "mock" quando `bin/lfa_core` ainda não foi compilado, para a
  GUI continuar utilizável em modo protótipo.
- Timeout de 30 s para segurança.

## Testes executados

Todos passaram (saídas em `output/`):

- `--determinizar`, `--minimizar`, `--complemento` (c/ trap) nos AFDs de
  `examples/`.
- `--uniao`, `--intersecao`, `--subtracao` em `examples/dois_afds.json`.
- `--testar-palavra` para palavras aceitas, rejeitadas e λ (`""`, `"&"`).
- `--testar-lote examples/palavras.txt` → relatório em
  `output/t_lote.txt` (2/6 aceitas, consistente com "termina em b").

Ponte Python testada com `CEngineBridge`:
- Binário é detectado (`is_binary_ready → True`).
- `run_operation`, `test_word`, `test_batch` retornam `mock=False` com stdout
  e caminho do output corretos.

## Dependências

```bash
pip install -r requirements.txt   # customtkinter, graphviz (Py), pillow
```

O **Graphviz nativo (`dot`)** é opcional — se ausente, a GUI exibe aviso e
continua funcionando (sem renderização de diagrama). Em macOS:
`brew install graphviz`.

## Para rodar a GUI

```bash
make
make gui          # ou: python3 src/gui/main.py
```
