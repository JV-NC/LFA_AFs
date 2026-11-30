# LFA_AFs — Simulador de Autômatos Finitos

Trabalho de Linguagens Formais e Autômatos. Lê autômatos (AFD, AFN e AFN-λ) de arquivos JSON, aplica conversões e operações e testa palavras. O núcleo é em **C**, e há duas formas de usar: uma **interface gráfica** (Python) e um **menu no terminal**.

## Como rodar

### Pré-requisitos

| Ferramenta | Para quê | Windows |
| --- | --- | --- |
| GCC + Make | compilar o C | [WinLibs](https://winlibs.com/) (MinGW-w64, 64 bits): `winget install BrechtSanders.WinLibs.POSIX.UCRT` |
| Python 3 | interface gráfica | [python.org](https://www.python.org/) |
| Graphviz | desenhar os diagramas | `winget install Graphviz.Graphviz` |

No Linux/macOS: `gcc`, `make`, `python3` e `graphviz` pelo gerenciador de pacotes.

### Passo a passo

Na pasta do projeto:

```
make gui-deps     # instala as bibliotecas Python (só na primeira vez)
make core         # compila o núcleo em C -> bin/lfa_core
make gui          # abre a interface gráfica
```

Para usar o menu no terminal (não precisa de Python nem Graphviz):

```
make cli
./bin/lfa_cli          # no Windows: .\bin\lfa_cli.exe
```

Se trocar de computador ou atualizar o código, rode `make clean` e `make core` de novo.

## Interface gráfica

1. **Carregar JSON** abre um arquivo (há exemplos em `examples/automatos/`). Se o arquivo tiver erro, um pop-up explica o motivo e ele não é aberto.
2. O seletor no topo (`automato1`, `automato2`, ..., `resultado`) escolhe **qual autômato** é desenhado e usado nas operações e testes.
3. **Operações 1 a 5** usam o autômato selecionado. O resultado aparece como `resultado`; com ele selecionado, a próxima operação é aplicada sobre ele (dá para encadear 1 → 2 → 3 → 4).
4. **Operações 6 a 8** (união, interseção, subtração) usam sempre o `automato1` e o `automato2` do arquivo.
5. **Testar Palavra** testa uma palavra (vazio ou `&` = λ). **Teste em Lote** testa um `.txt` com uma palavra por linha.
6. **Exportar AF** salva o autômato selecionado em JSON; **Exportar Diagrama** salva a imagem (PNG, SVG ou PDF).

## Menu no terminal

Mesmas operações, escolhidas por número. Cada resultado vira um novo autômato na lista (`AF[0]`, `AF[1]`, ...), e as operações perguntam qual usar. Também abre e salva o formato texto `.af` e mostra a tabela de transições (opção 11).

## O que cada operação faz

| Operação | Entrada | Como funciona |
| --- | --- | --- |
| Remover múltiplos iniciais | AFN com 2+ iniciais | cria um novo estado inicial com transições λ para os antigos |
| Remover λ | AFN-λ | calcula o fecho-λ de cada estado e refaz transições e finais |
| Determinizar | AFN ou AFN-λ | construção de subconjuntos (com fecho-λ); cada estado do AFD é um conjunto de estados |
| Minimizar | AFD | remove inalcançáveis, completa com estado poço e junta estados equivalentes (tabela de pares) |
| Complemento | AFD | completa com estado poço e inverte finais e não finais |
| União / Interseção / Subtração | 2 autômatos | autômato produto (pares de estados); alfabetos diferentes são unidos. Na interface, AFN é determinizado antes automaticamente; no menu do terminal, determinize antes (opção 3) |

## Formato dos arquivos

**JSON** (`automato2`, `automato3`... são opcionais):

```json
{
  "automato1": {
    "alfabeto": ["a", "b"],
    "estados": ["q0", "q1"],
    "estado-inicial": "q0",
    "estados-finais": ["q1"],
    "transicoes": [
      ["q0", "q1", "b"],
      ["q0", "q0", "a"],
      ["q1", "q1", "b"],
      ["q1", "q0", "a"]
    ],
    "descricao": "termina em b"
  }
}
```

- Transição: `[origem, destino, símbolo]`; λ é escrito como `&`.
- Vários iniciais: use `"estados-iniciais": ["q0", "q1"]`.
- Cada símbolo do alfabeto tem 1 caractere.

**TXT (teste em lote):** uma palavra por linha; linha vazia ou `&` = λ.

## Pastas

```
src/            código C (núcleo e menu) e src/gui/ (interface em Python)
include/        cabeçalhos .h
examples/
  automatos/    autômatos de exemplo (.json e .af)
  invalidos/    arquivos com erro, para ver as mensagens de validação
  palavras/     listas de palavras para o teste em lote
  validacao/    resultados já gerados das operações
```
