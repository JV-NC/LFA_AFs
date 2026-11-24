# 📘 Especificação Arquitetural e Plano de Desenvolvimento — Sistema LFA

> **Projeto:** Simulador e Manipulador de Autômatos Finitos ($AFD$ / $AFN$ / $AFN$-$\lambda$)  
> **Tecnologias:** C puro (Core Algorítmico CLI) + Python / CustomTkinter (GUI + Visualização Graphviz)  
> **Modo de Operação:** Execução de binário nativo via `subprocess` com troca de dados estruturada em JSON e fallback para desenvolvimento independente via stubs.

---

## 1. Visão Geral da Arquitetura

O sistema adota uma arquitetura desacoplada em duas camadas principais:

1. **Back-end em C (Core Engine):** Responsável pelas estruturas de dados de alta performance, parsers JSON nativos, transformações de automatos ($AFN$-$\lambda \rightarrow AFN \rightarrow AFD \rightarrow AFD$ Mínimo), operações formais de teoria dos conjuntos ($\overline{A}$, $A \cup B$, $A \cap B$, $A - B$) e execução de testes de aceitação de palavras (unitário e em lote). Compilado em um binário nativo executado via CLI.
2. **Front-end em Python (Interface Gráfica + Renderizador visual):** Construído com CustomTkinter, gerencia a interface do usuário, seleção de autômatos, exibição de relatórios e visualização dinâmica dos grafos de estados via Graphviz. Se conecta ao C através de um módulo bridge (`CEngineBridge`).

```text
        +-------------------------------------------------------+
        |            GUI Python (CustomTkinter)                 |
        |  - Seleção & Alternância de Autômatos (Multi-AF)      |
        |  - Renderização de Diagramas (Graphviz/DOT)           |
        |  - Exportação de AF (JSON) & Exportação de Diagramas |
        |  - Execução de Testes Unitários e em Lote             |
        +---------------------------+---------------------------+
                                    |
                    Chamada CLI via | subprocess.run()
                    Passando args   | e caminhos .json / .txt
                                    v
        +-------------------------------------------------------+
        |                 Binário Nativo C (lfa_core)           |
        |  - Parser JSON C          - Algoritmo Hopcroft/Tabela |
        |  - $\varepsilon$-Closure        - Produto Cartesiano        |
        |  - Subconjuntos           - Simulador BFS/Backtracking|
        +---------------------------+---------------------------+
                                    |
                                    v
                    Gera JSON / Relatório TXT na pasta
                                output/
```

---

## 2. Histórico de Atualizações da Sprint (Novidades & Decisões de Design)

Nesta sprint foram implementadas melhorias críticas para a estabilidade, usabilidade e portabilidade do sistema:

1. **Desacoplamento e Suporte a Stub/Mock (`bridge.py`):**
   - O Python GUI opera perfeitamente mesmo quando o binário C ainda não foi compilado na máquina. Ele emite avisos explicativos e simula retornos para permitir o desenvolvimento paralelo de front-end e back-end.
2. **Resolução de Path do Graphviz no Windows (`visualizer.py`):**
   - Adicionada detecção e injeção dinâmica de caminhos (`_ensure_graphviz_in_path()`) para localizar automaticamente o executável `dot.exe` (ex: `C:\Program Files\Graphviz\bin`) quando instalado via `winget` ou instaladores silenciosos sem PATH configurado.
3. **Separação Clara das Funcionalidades de Exportação:**
   - **Exportar AF (`💾 Exportar AF`):** Converte qualquer autômato carregado ou transformado em um arquivo `.json` válido no padrão estrito de entrada (com a chave raiz `"automato1"`, normalização de transições-$\lambda$ para `"&"` e preservação de metadados).
   - **Exportar Diagrama (`🖼️ Exportar Diagrama`):** Renderiza o diagrama visual do autômato atualmente selecionado nos formatos `.png`, `.svg` ou `.pdf` com renderização limpa (fundo claro) para apresentações e documentos.
4. **Suporte a Múltiplos Autômatos no JSON:**
   - A GUI lê dinamicamente as chaves presentes no JSON (`automato1`, `automato2`, etc.) e disponibiliza um seletor no topo da visualização, permitindo inspecionar cada autômato individualmente antes de rodar operações binárias.

---

## 3. Estrutura de Diretórios Atualizada

```text
lfa_project/
├── bin/                        # Binários compilados (lfa_core.exe para Windows ou lfa_core para Linux)
│   └── .gitkeep
├── output/                     # Diretório padrão para JSONs exportados, diagramas PNG/SVG e relatórios
│   └── .gitkeep
├── examples/                   # Exemplos de autômatos e testes fornecidos
│   ├── afd_parcial.json
│   ├── afd_simples.json
│   ├── dois_afds.json
│   └── lote_palavras.txt
├── src/
│   ├── c/                      # Core Algorítmico em C Puro
│   │   ├── main.c              # Ponto de entrada CLI e parser de argumentos
│   │   ├── automato.h          # Structs, constantes e protótipos de funções
│   │   ├── automato.c          # Gestão de memória e utilitários de autômato
│   │   ├── json_parser.c       # Leitura e escrita de arquivos JSON em C
│   │   ├── conversoes.c        # Pipeline: Múltiplos Iniciais -> AFN -> AFD -> AFD-Min
│   │   ├── operacoes.c         # Teoria dos Conjuntos: Complemento, União, Interseção, Subtração
│   │   └── simulador.c         # Algoritmos de validação de palavras (Unitário e Lote)
│   └── gui/                    # Interface Gráfica em Python
│       ├── main.py             # Aplicação CustomTkinter principal
│       ├── bridge.py           # Wrapper de comunicação subprocess com o binário C
│       ├── visualizer.py       # Renderização Graphviz e exportação de JSON/Diagramas
│       └── components/         # Módulos de interface reutilizáveis
│           ├── __init__.py
│           ├── sidebar.py      # Painel de operações e exportações
│           └── text_runner.py  # Painel de simulação de palavras e logs
├── Makefile                    # Automação de compilação C e execução da GUI
├── requirements.txt            # Dependências Python (customtkinter, graphviz, pillow)
└── plano_desenvolvimento_arquitetura_lfa.md  # Especificação arquitetural do projeto
```

---

## 4. Especificação dos Formatos de Dados

### 4.1 Formato de Entrada/Saída JSON (`.json`)
Os arquivos JSON contêm um (`automato1`) ou múltiplos autômatos (`automato1`, `automato2`).

* **Convenção de Transição-$\lambda$ ($\varepsilon$):** É representado pelo caractere `"&"` nos arquivos de saída e aceita `"&"`, `"lambda"` ou `""` na leitura.
* **Estados Iniciais:** Suporta tanto a chave estrita `"estado-inicial": "q0"` quanto `"estados-iniciais": ["q0", "q1"]` (para $AFN$ com múltiplos iniciais).

```json
{
  "automato1": {
    "alfabeto": ["a", "b"],
    "estados": ["q0", "q1"],
    "estado-inicial": "q0",
    "estados-finais": ["q1"],
    "transicoes": [
      ["q0", "q0", "a"],
      ["q0", "q1", "b"],
      ["q1", "q0", "a"],
      ["q1", "q1", "b"]
    ],
    "descricao": "Reconhece palavras terminadas em b"
  }
}
```

### 4.2 Formato de Teste em Lote (`.txt`)
Arquivo simples de texto com uma palavra por linha. Linhas em branco ou contendo `&` representam a palavra vazia ($\lambda$).

```text
a
ab
abb
baba
&
```

---

## 5. Contrato da Interface CLI (Comandos do Executável C)

O executável `lfa_core` é acionado pela GUI Python enviando parâmetros padronizados via CLI.

| Operação | Comando do Executável C | Descrição / Saída |
| :--- | :--- | :--- |
| **Remover Múltiplos Iniciais** | `./bin/lfa_core --remover-mult-iniciais -i in.json -o out.json` | Gera $AFN$ equivalente com estado inicial único |
| **Remover $\lambda$-transições** | `./bin/lfa_core --remover-lambda -i in.json -o out.json` | Aplica $\varepsilon$-closure e gera $AFN$ simples |
| **Determinização** | `./bin/lfa_core --determinizar -i in.json -o out.json` | Aplica algoritmos de construção de subconjuntos |
| **Minimização** | `./bin/lfa_core --minimizar -i in.json -o out.json` | Gera $AFD$ Mínimo (Hopcroft / Tabela de Equivalência) |
| **Complemento** | `./bin/lfa_core --complemento -i in.json -o out.json` | Inverte estados finais (aplica estado poço se for parcial) |
| **União** | `./bin/lfa_core --uniao -i dois_afds.json -o out.json` | Produto Cartesiano ($A \cup B$) |
| **Interseção** | `./bin/lfa_core --intersecao -i dois_afds.json -o out.json` | Produto Cartesiano ($A \cap B$) |
| **Subtração** | `./bin/lfa_core --subtracao -i dois_afds.json -o out.json` | Operação ($A \cap \overline{B}$) |
| **Testar Palavra Única** | `./bin/lfa_core --testar-palavra "ababb" -i in.json` | Imprime `ACEITA` ou `REJEITADA` no stdout |
| **Testar Lote (.txt)** | `./bin/lfa_core --testar-lote lote.txt -i in.json -o relatorio.txt` | Salva o relatório de validação por palavra em texto |

---

## 6. Estrutura de Dados do Core C (`src/c/automato.h`)

Para performance e facilidade de manipulação, o C trabalha internamente com índices numéricos (`int`), usando tabelas de símbolos para mapear os nomes das strings (`"q0"`, `"q1"`) na entrada e na saída.

```c
#ifndef AUTOMATO_H
#define AUTOMATO_H

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>

#define MAX_NOME_ESTADO 64
#define SIMBOLO_LAMBDA '&'

typedef enum {
    TIPO_AFD,
    TIPO_AFN,
    TIPO_AFN_LAMBDA
} TipoAutomato;

typedef struct {
    int estado_destino;
    char simbolo; // Caractere do alfabeto ou SIMBOLO_LAMBDA
} Transicao;

typedef struct {
    TipoAutomato tipo;
    int num_estados;
    char **nomes_estados;     // ID (int) -> Nome Original (String)

    int num_simbolos;
    char *alfabeto;           // Array de caracteres do alfabeto

    int *estados_iniciais;    // IDs dos estados iniciais
    int num_iniciais;

    bool *estados_finais;     // Vetor booleano indexado por ID

    Transicao **transicoes;   // Array de listas de transições por estado
    int *num_transicoes;      // Quantidade de transições de cada estado
    char *descricao;
} Automato;

// Protótipos das Operações
Automato* criar_automato(int num_estados, int num_simbolos);
void liberar_automato(Automato *af);
Automato* clonar_automato(const Automato *src);

// Leitura e Escrita JSON
Automato* carregar_automato_json(const char *caminho_arquivo, const char *chave_automato);
bool salvar_automato_json(const char *caminho_arquivo, const Automato *af, const char *chave_automato);

// Algoritmos de Conversão e Minimização
Automato* converter_multiplos_iniciais(const Automato *afn);
Automato* remover_transicoes_lambda(const Automato *afn_l);
Automato* converter_afn_para_afd(const Automato *afn);
Automato* minimizar_afd(const Automato *afd);

// Algoritmos Teóricos de Conjuntos
Automato* complemento_afd(const Automato *afd);
Automato* uniao_afd(const Automato *afd1, const Automato *afd2);
Automato* intersecao_afd(const Automato *afd1, const Automato *afd2);
Automato* subtracao_afd(const Automato *afd1, const Automato *afd2);

// Validação e Simulação
bool testar_palavra(const Automato *af, const char *palavra);
void testar_lote_palavras(const Automato *af, const char *caminho_txt_in, const char *caminho_out);

#endif // AUTOMATO_H
```

---

## 7. Diretrizes Críticas para o Desenvolvimento Futuro

Para garantir a continuidade e a qualidade nas próximas sprints de desenvolvimento do Core em C e das integrações avançadas, o grupo deve seguir atentamente os seguintes requisitos:

### 7.1 Completação do $AFD$ (Estado Poço / Trap State)
- Operações como **Complemento** ($\overline{A}$) exigem estritamente que o $AFD$ seja **total/completo** (isto é, todo estado deve possuir transição para cada símbolo do alfabeto).
- **Diretriz C:** Antes de realizar a inversão de estados finais e não-finais no complemento, o módulo `operacoes.c` deve verificar se existem transições ausentes. Caso existam, deve-se criar dinamicamente um estado poço (ex: `d` ou `q_dead`), redirecionar as transições faltantes para ele e torná-lo um estado de rejeição (não-final).

### 7.2 Tratamento Rigoroso de Transições-$\lambda$
- O parser em C deve reconhecer `&`, `lambda` ou a string vazia `""` como transições nulas ($\varepsilon$).
- Na serialização JSON gerada pelo C, o símbolo de transição-$\lambda$ deve ser padronizado obrigatoriamente como `"&"`.

### 7.3 Determinização e Nomeação de Novos Estados
- Ao converter um $AFN$ para $AFD$ via construção de subconjuntos, cada novo estado representa um conjunto de estados do $AFN$ (ex: $\{q_0, q_1\}$).
- **Diretriz C:** O nome formatado do novo estado gerado no JSON deve ser amigável (ex: `"q0_q1"` ou `"{q0,q1}"`), ordenando os rótulos internos para evitar duplicações como `"{q1,q0}"`.

### 7.4 Minimização de $AFD$
- Deve tratar adequadamente estados inalcançáveis (eliminando-os antes de montar a tabela de distinção ou aplicar o algoritmo de Hopcroft).
- Estados poço devem participar do processo de partição normal para garantir a minimalidade correta do autômato resultante.

### 7.5 Robustez na Comunicação subprocess C $\leftrightarrow$ Python
- O C deve retornar código de saída `0` para execuções bem-sucedidas e códigos não-nulos (`1`, `2`) acompanhados de mensagens claras na saída de erro padrão (`fprintf(stderr, ...)`).
- A interface Python continuará capturando essas mensagens via `subprocess.run(..., capture_output=True)` e exibindo no painel lateral de logs.

---

## 8. Automação de Build via `Makefile`

```makefile
CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -O2
SRC_C = $(wildcard src/c/*.c)
OBJ = $(SRC_C:.c=.o)

ifeq ($(OS),Windows_NT)
    TARGET = bin/lfa_core.exe
    RM = del /Q
    PYTHON = python
else
    TARGET = bin/lfa_core
    RM = rm -rf
    PYTHON = python3
endif

.PHONY: all build clean run gui-deps

all: build

build: $(TARGET)

$(TARGET): $(SRC_C)
	@mkdir -p bin output
	$(CC) $(CFLAGS) $(SRC_C) -o $(TARGET)
	@echo "-> Binario C compilado com sucesso em: $(TARGET)"

run: build
	$(PYTHON) src/gui/main.py

gui-deps:
	pip install -r requirements.txt

clean:
	$(RM) bin/* output/* src/c/*.o
	@echo "-> Limpeza concluida."
```