# ==============================================================================
# Configurações do Compilador e Diretórios
# ==============================================================================
CC        = gcc
CFLAGS    = -Wall -Wextra -std=c11 -O2 -Iinclude
SRC_DIR   = src
INC_DIR   = include
BUILD_DIR = build
BIN_DIR   = bin
OUT_DIR   = output

# Detecção de Sistema Operacional
# PYTHON: prefere o Python do .venv local (criado com Python 3.15+ e Tk 9.1),
# caindo no python/python3 do sistema só se o venv não existir. Isso evita o
# bug de "GUI em branco" quando o python do PATH é mais antigo que o do venv
# (CustomTkinter 6 exige o Tk 9.1 que vem com Python 3.15+).
ifeq ($(OS),Windows_NT)
    EXT    = .exe
    PYTHON ?= $(shell test -x .venv/Scripts/python.exe && echo .venv/Scripts/python.exe || echo python)
else
    EXT    =
    PYTHON ?= $(shell test -x .venv/bin/python && echo .venv/bin/python || echo python3)
endif

TARGET_CORE = $(BIN_DIR)/lfa_core$(EXT)
TARGET_CLI  = $(BIN_DIR)/lfa_cli$(EXT)

# ==============================================================================
# Fontes e Objetos (.c/.h -> build/*.o)
# Ignora src/c/ intencionalmente (arquivos vazios)
# ==============================================================================
HEADERS = $(wildcard $(INC_DIR)/*.h)

# Módulos compartilhados do autômato
LIB_SRCS = \
	$(SRC_DIR)/af.c \
	$(SRC_DIR)/af_io.c \
	$(SRC_DIR)/af_json.c \
	$(SRC_DIR)/conversions.c \
	$(SRC_DIR)/operations.c \
	$(SRC_DIR)/simulator.c

# Ponto de entrada do binário usado pela GUI Python
# (OBS: se apenas main.c tiver int main(), mova lfa_core.c para LIB_SRCS e use main.c aqui)
CORE_ENTRY = $(SRC_DIR)/lfa_core.c
CLI_ENTRY  = $(SRC_DIR)/main.c

LIB_OBJS  = $(patsubst $(SRC_DIR)/%.c,$(BUILD_DIR)/%.o,$(LIB_SRCS))
CORE_OBJ  = $(patsubst $(SRC_DIR)/%.c,$(BUILD_DIR)/%.o,$(CORE_ENTRY))
CLI_OBJ   = $(patsubst $(SRC_DIR)/%.c,$(BUILD_DIR)/%.o,$(CLI_ENTRY))

# ==============================================================================
# Alvos Principais
# ==============================================================================
.PHONY: all dirs objs core cli gui run gui-deps clean

all: core

# Cria pastas de forma portátil (sem gerar pasta "-p" no Windows)
dirs:
	@$(PYTHON) -c "import os; [os.makedirs(d, exist_ok=True) for d in ('$(BUILD_DIR)', '$(BIN_DIR)', '$(OUT_DIR)')]"

# 1. Compila apenas os arquivos objeto (.c + include/*.h -> build/*.o)
objs: dirs $(LIB_OBJS) $(CORE_OBJ)
	@echo "-> Objetos (.o) compilados em $(BUILD_DIR)/"

# Regra genérica de compilação incremental: recompila o .o se o .c ou qualquer .h mudar
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c $(HEADERS) | dirs
	$(CC) $(CFLAGS) -c $< -o $@

# 2. Linka os .o no executável esperado pela GUI (bin/lfa_core.exe ou bin/lfa_core)
core: dirs $(TARGET_CORE)

$(TARGET_CORE): $(LIB_OBJS) $(CORE_OBJ)
	$(CC) $(CFLAGS) $^ -o $@
	@echo "-> Core C compilado com sucesso em: $@"

# (Opcional) Compila o executável de terminal a partir de src/main.c
cli: dirs $(TARGET_CLI)

$(TARGET_CLI): $(LIB_OBJS) $(CLI_OBJ)
	$(CC) $(CFLAGS) $^ -o $@
	@echo "-> CLI C compilada com sucesso em: $@"

# 3. Compila os .o + core C e abre a interface gráfica Python
gui: core
	$(PYTHON) $(SRC_DIR)/gui/main.py

run: gui

# Instala dependências do frontend Python
gui-deps:
	$(PYTHON) -m pip install -r requirements.txt

# Remove .o e binários preservando .gitkeep
clean:
	@$(PYTHON) -c "import pathlib; [p.unlink() for d in ('$(BUILD_DIR)', '$(BIN_DIR)') if pathlib.Path(d).exists() for p in pathlib.Path(d).glob('*') if p.is_file() and p.name != '.gitkeep']"
	@echo "-> Limpeza de $(BUILD_DIR)/ e $(BIN_DIR)/ concluida."