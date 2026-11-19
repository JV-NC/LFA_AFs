# 📘 Especificação Arquitetural e Plano de Desenvolvimento — Sistema LFA

> **Projeto:** Simulador e Manipulador de Autômatos Finitos (AFD / AFN / AFN-$\lambda$)  
> **Tecnologias:** C puro (Core Algorítmico CLI) + Python / CustomTkinter (GUI + Visualização Graphviz)  
> **Modo de Operação:** Execução de binário nativo via `subprocess` com troca de dados estruturada em JSON  

---

## 1. Visão Geral da Arquitetura

O sistema é dividido em duas camadas desacopladas:

1. **Back-end em C (Core Engine):** Responsável por todas as estruturas de dados, parsers JSON, transformações (conversões de AFN-$\lambda \rightarrow$ AFN $\rightarrow$ AFD $\rightarrow$ AFD Mínimo), operações de teoria dos conjuntos (complemento, união, interseção, subtração) e simulação de palavras (unitária e em lote). Compilado em um binário único e executado via linha de comando (CLI).
2. **Front-end em Python (Interface Gráfica + Renderização):** Responsável pela interação do usuário, gerenciamento de arquivos, renderização visual dos diagramas de estados (Graphviz/DOT) e chamada do binário C através do pacote `subprocess`.

```
        +-------------------------------------------------------+
        |                 GUI Python (Tkinter/PySide)           |
        |  - Seleção/Edição de JSON  - Renderização de Grafos   |
        |  - Entrada de Palavras     - Exibição de Relatórios   |
        +---------------------------+---------------------------+
                                    |
                    Chamada CLI via | subprocess.run()
                    Passando args   | e caminhos de arquivos .json / .txt
                                    v
        +-------------------------------------------------------+
        |                 Binário Nativo C (lfa_core)            |
        |  - Parser JSON C          - Algoritmo Hopcroft/Tabela |
        |  - Epsilon-Closure        - Produto Cartesiano        |
        |  - Subconjuntos           - Simulador BFS/Backtracking|
        +---------------------------+---------------------------+
                                    |
                                    v
                    Gera JSON / Relatório TXT na pasta
                                output/
```

---

## 2. Estrutura de Diretórios do Projeto

```text
lfa_project/
├── bin/                        # Binários compilados (.exe para Windows ou executável Linux)
│   └── .gitkeep
├── output/                     # Diretório padrão de saída (JSONs exportados, diagramas PNG/DOT)
│   └── .gitkeep
├── examples/                   # Exemplos de testes fornecidos
│   ├── afd_parcial.json
│   ├── afd_simples.json
│   ├── dois_afds.json
│   └── lote_palavras.txt
├── src/
│   ├── c/                      # Código fonte em C Puro
│   │   ├── main.c              # Ponto de entrada CLI (parseia argumentos e invoca rotinas)
│   │   ├── automato.h          # Definições de structs, constantes e protótipos
│   │   ├── automato.c          # Operações de memória (criar, clonar, liberar, imprimir)
│   │   ├── json_parser.c       # Leitura e escrita de arquivos JSON
│   │   ├── conversoes.c        # AFN-lambda -> AFN -> AFD -> AFD-Min
│   │   ├── operacoes.c         # Complemento, União, Interseção, Subtração
│   │   └── simulador.c         # Teste de palavras (unitário e lote)
│   └── gui/                    # Código fonte da Interface Gráfica em Python
│       ├── main.py             # Ponto de entrada da GUI
│       ├── bridge.py           # Módulo wrapper para detectar SO e executar o binário C
│       ├── visualizer.py       # Gerador de diagramas de autômato com Graphviz
│       └── components/         # Widgets e painéis customizados
│           ├── __init__.py
│           ├── sidebar.py      # Painel de operações
│           └── text_runner.py  # Caixa de teste de palavras
├── Makefile                    # Automação de compilação C e execução da GUI
├── requirements.txt            # Dependências Python (graphviz, customtkinter, pillow)
└── README.md                   # Instruções de instalação e uso
```

---

## 3. Especificação de Formatos de Entrada e Saída

### 3.1 Formato de Entrada JSON (`.json`)
A aplicação aceita arquivos JSON contendo um (`automato1`) ou dois autômatos (`automato1` e `automato2`).

* Convenciona-se o caractere `&` ou a string `"&"` / `""` para representar a **transição-$\lambda$ ($\varepsilon$)** nos arquivos de entrada.

#### Exemplo A: Autômato Único (`afd_simples.json`)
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

#### Exemplo B: Dois Autômatos para Operações Binárias (`dois_afds.json`)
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
    ]
  },
  "automato2": {
    "alfabeto": ["a", "b"],
    "estados": ["p0", "p1"],
    "estado-inicial": "p0",
    "estados-finais": ["p1"],
    "transicoes": [
      ["p0", "p1", "a"],
      ["p0", "p0", "b"],
      ["p1", "p1", "a"],
      ["p1", "p1", "b"]
    ],
    "descricao": "Autômato secundário para testes de união e interseção"
  }
}
```

---

### 3.2 Formato de Teste em Lote (`.txt`)
Arquivo simples de texto com uma palavra por linha. Linhas vazias representam a palavra vazia ($\lambda$).

```text
a
ab
abb
baba
&
```

---

## 4. Contrato da Interface CLI (Comandos do Executável C)

O executável C (`lfa_core`) receberá ordens via flags no terminal. O Python construirá a chamada dinâmica dependendo da ação do usuário.

| Operação | Comando do Executável C | Descrição da Saída |
| :--- | :--- | :--- |
| **Converter Múltiplos Iniciais** | `./bin/lfa_core --remover-mult-iniciais -i entrada.json -o output/resultado.json` | Gera AFN com estado inicial único |
| **Remover $\lambda$-transições** | `./bin/lfa_core --remover-lambda -i entrada.json -o output/resultado.json` | Aplica $\varepsilon$-closure e gera AFN simples |
| **Determinização** | `./bin/lfa_core --determinizar -i entrada.json -o output/resultado.json` | Aplica construção de subconjuntos |
| **Minimização** | `./bin/lfa_core --minimizar -i entrada.json -o output/resultado.json` | Gera AFD mínimo (Hopcroft/Tabela) |
| **Complemento** | `./bin/lfa_core --complemento -i entrada.json -o output/resultado.json` | Inverte estados finais (aplica estado poço se preciso) |
| **União** | `./bin/lfa_core --uniao -i dois_afds.json -o output/resultado.json` | Produto cartesiano ($A \cup B$) |
| **Interseção** | `./bin/lfa_core --intersecao -i dois_afds.json -o output/resultado.json` | Produto cartesiano ($A \cap B$) |
| **Subtração** | `./bin/lfa_core --subtracao -i dois_afds.json -o output/resultado.json` | Operação ($A \cap \overline{B}$) |
| **Testar Palavra Única** | `./bin/lfa_core --testar-palavra "ababb" -i entrada.json` | Retorna status `ACEITA` ou `REJEITADA` via stdout/JSON |
| **Testar Lote (.txt)** | `./bin/lfa_core --testar-lote lote.txt -i entrada.json -o output/relatorio.txt` | Salva o relatório de cada palavra em arquivo |

---

## 5. Arquitetura das Estruturas de Dados em C (`src/c/automato.h`)

Para maximizar a eficiência e facilitar a depuração, o Core em C trabalhará internamente com matrizes/listas indexadas por números inteiros, convertendo os nomes dos estados (`"q0"`, `"p1"`) para IDs numéricos apenas durante o parsing.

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
    char simbolo; // Símbolo do alfabeto ou SIMBOLO_LAMBDA
} Transicao;

typedef struct {
    TipoAutomato tipo;
    int num_estados;
    char **nomes_estados;     // Mapeamento: ID (int) -> Nome (String)
    
    int num_simbolos;
    char *alfabeto;           // Array de caracteres válidos
    
    int *estados_iniciais;    // IDs dos estados iniciais
    int num_iniciais;
    
    bool *estados_finais;     // Array booleano indexado por ID de estado
    
    // Lista de Adjancência de Transições
    Transicao **transicoes;   // Array de ponteiros para lista de transições por estado
    int *num_transicoes;      // Quantidade de transições de cada estado
    char *descricao;
} Automato;

// --- Protótipos de Funções ---
Automato* criar_automato(int num_estados, int num_simbolos);
void liberar_automato(Automato *af);
Automato* clonar_automato(const Automato *src);

// Parsers
Automato* carregar_automato_json(const char *caminho_arquivo, const char *chave_automato);
bool salvar_automato_json(const char *caminho_arquivo, const Automato *af, const char *chave_automato);

// Algoritmos do Grupo 1 (Pipeline)
Automato* converter_multiplos_iniciais(const Automato *afn);
Automato* remover_transicoes_lambda(const Automato *afn_l);
Automato* converter_afn_para_afd(const Automato *afn);
Automato* minimizar_afd(const Automato *afd);

// Algoritmos do Grupo 2 (Operações)
Automato* complemento_afd(const Automato *afd);
Automato* uniao_afd(const Automato *afd1, const Automato *afd2);
Automato* intersecao_afd(const Automato *afd1, const Automato *afd2);
Automato* subtracao_afd(const Automato *afd1, const Automato *afd2);

// Algoritmos do Grupo 3 (Simulação)
bool testar_palavra(const Automato *af, const char *palavra);
void testar_lote_palavras(const Automato *af, const char *caminho_txt_in, const char *caminho_out);

#endif // AUTOMATO_H
```

---

## 6. Módulo de Integração Python $\leftrightarrow$ C (`src/gui/bridge.py`)

O script Python detecta o sistema operacional do usuário, garante a presença do binário compilado e executa a operação desejada.

```python
import sys
import os
import subprocess
import json
from pathlib import Path

class CEngineBridge:
    def __init__(self):
        self.base_dir = Path(__file__).resolve().parent.parent.parent
        self.bin_dir = self.base_dir / "bin"
        self.output_dir = self.base_dir / "output"
        self.output_dir.mkdir(exist_ok=True)
        
        # Detecção de SO
        if sys.platform.startswith("win"):
            self.exe_path = self.bin_dir / "lfa_core.exe"
        else:
            self.exe_path = self.bin_dir / "lfa_core"

    def is_binary_ready(self) -> bool:
        return self.exe_path.exists()

    def run_operation(self, flag: str, input_json: str, extra_arg: str = None) -> dict:
        """Executa o C via subprocess e retorna o caminho do arquivo resultante ou resposta."""
        if not self.is_binary_ready():
            raise FileNotFoundError(f"Binário não encontrado em: {self.exe_path}. Execute 'make' primeiro.")

        output_json = self.output_dir / "resultado.json"
        
        cmd = [str(self.exe_path), flag, "-i", str(input_json), "-o", str(output_json)]
        if extra_arg:
            cmd.extend(["-e", str(extra_arg)])

        result = subprocess.run(cmd, capture_output=True, text=True)

        if result.returncode != 0:
            raise RuntimeError(f"Erro na execução em C:\n{result.stderr}")

        return {
            "stdout": result.stdout,
            "output_json": output_json if output_json.exists() else None
        }
```

---

## 7. Visualização de Grafos com Graphviz (`src/gui/visualizer.py`)

Módulo encarregado de ler o arquivo `.json` (de entrada ou gerado pelo C) e renderizar um diagrama visual com visual profissional.

```python
import graphviz
import json
from pathlib import Path

def render_automaton_to_image(json_path: str, output_image_path: str, automaton_key: str = "automato1") -> str:
    """Gera uma imagem PNG do autômato contido no arquivo JSON."""
    with open(json_path, 'r', encoding='utf-8') as f:
        data = json.load(f)

    if automaton_key not in data:
        raise KeyError(f"Chave '{automaton_key}' não encontrada no JSON.")

    af_data = data[automaton_key]
    
    # Cria o grafo direcionado
    dot = graphviz.Digraph(comment=af_data.get("descricao", "Autômato"), format="png")
    dot.attr(rankdir="LR", size="8,5")

    # Nó invisível para apontar para o estado inicial
    dot.node("", shape="none", height="0", width="0")

    estados_finais = set(af_data.get("estados-finais", []))
    estado_inicial = af_data.get("estado-inicial", "")

    # Adiciona nós
    for estado in af_data.get("estados", []):
        shape = "doublecircle" if estado in estados_finais else "circle"
        dot.node(estado, estado, shape=shape)

    # Aresta inicial
    if estado_inicial:
        dot.edge("", estado_inicial)

    # Adiciona transições
    for origem, destino, simbolo in af_data.get("transicoes", []):
        label_simbolo = "λ" if simbolo in ["&", "lambda", ""] else simbolo
        dot.edge(origem, destino, label=f" {label_simbolo} ")

    # Renderiza e salva
    out_path = Path(output_image_path)
    output_filename = dot.render(filename=out_path.stem, directory=out_path.parent, cleanup=True)
    return output_filename
```

---

## 8. Automação de Build com `Makefile`

O `Makefile` unifica o fluxo de compilação C e inicialização do sistema Python.

```makefile
# Configurações de Compilador
CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -O2
SRC_C = $(wildcard src/c/*.c)
OBJ = $(SRC_C:.c=.o)

# Detecção do Sistema Operacional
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

---

## 9. Design do Layout da Interface Gráfica (Python / CustomTkinter)

A interface é dividida em **3 Áreas Principais**:

```text
+-----------------------------------------------------------------------------------+
|  LFA Studio — Simulador & Manipulador de Autômatos Finitos                        |
+-------------------+------------------------------------------+--------------------+
| PAINEL DE CONTROLE| VISUALIZADOR DE DIAGRAMA                 | PAINEL DE TESTES   |
|                   |                                          |                    |
| [📁 Carregar JSON]| +--------------------------------------+ | 🧪 Testar Palavra  |
|                   | |                                      | | [ Entrada texto  ] |
| --- OPERAÇÕES --- | |   (Imagem gerada via Graphviz)       | | [ Botão: Testar ]|
| [1. AFN-λ -> AFN] | |                                      | | Status: ACEITA   |
| [2. AFN -> AFD]   | |     (q0) ===== a =====> ((q1))       | |                    |
| [3. Minimizar]    | |                                      | | 📄 Teste em Lote |
| [4. Complemento]  | |                                      | | [📁 SelecionarTxt]|
| [5. União / Inter]| +--------------------------------------+ | [ Gerar Relatório] |
|                   | Informações do JSON:                     |                    |
| [💾 Exportar AF]  | Estados: q0, q1 | Alfabeto: a, b         | 📜 Logs do C:      |
|                   | Inicial: q0    | Finais: q1              | > Status OK (0)    |
+-------------------+------------------------------------------+--------------------+
```

---

## 10. Divisão Pragmática de Tarefas para Entrega Imediata

Como a entrega é até amanhã, o trabalho deve ser dividido paralelamente em **4 frentes de ação contínua**:

* **Integrante 1 (Base C & JSON Engine):**
  * Implementar `automato.h`, `automato.c` e o parser JSON (usando `cJSON` ou parser customizado em C).
  * Garantir as funções `carregar_json`, `salvar_json`, `clonar_automato` e `liberar_memoria`.
* **Integrante 2 (Pipeline de Conversão & Operações em C):**
  * Implementar Remoção de Múltiplos Iniciais $\rightarrow$ $\varepsilon$-Closure $\rightarrow$ Determinização (Subconjuntos) $\rightarrow$ Minimização.
  * Implementar Complemento, União e Interseção (Produto Cartesiano).
* **Integrante 3 (Simulador & Testes em C):**
  * Implementar a função de reconhecimento de palavras (com backtracking para AFN/AFN-$\lambda$).
  * Criar o leitor de lote `.txt` e exportador de relatórios.
  * Integrar todas as rotinas no arquivo `src/c/main.c` tratando as flags da CLI.
* **Integrante 4 (GUI Python & Graphviz):**
  * Criar a tela principal em Python (`CustomTkinter` ou `Tkinter`).
  * Implementar a ponte `CEngineBridge` (`subprocess`) e a visualização dinâmica dos diagramas com `graphviz`.
  * Realizar os testes de integração finais entre o Python e o executável C.