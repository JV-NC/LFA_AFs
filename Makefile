CC       = gcc
CFLAGS   = -Wall -Wextra -std=c11 -D_POSIX_C_SOURCE=200809L -Iinclude
LDFLAGS  =

SRC_DIR  = src
OBJ_DIR  = build
BIN_DIR  = bin
OUT_DIR  = output

# Entry-points (cada um vira um binário próprio, não entra em COMMON)
ENTRY_CLI_INTERACTIVE = $(SRC_DIR)/main.c
ENTRY_CLI_JSON        = $(SRC_DIR)/lfa_core.c

# Objetos comuns: tudo em src/*.c EXCETO os entry-points
COMMON_SRCS = $(filter-out $(ENTRY_CLI_INTERACTIVE) $(ENTRY_CLI_JSON), $(wildcard $(SRC_DIR)/*.c))
COMMON_OBJS = $(patsubst $(SRC_DIR)/%.c, $(OBJ_DIR)/%.o, $(COMMON_SRCS))

MAIN_OBJ      = $(OBJ_DIR)/main.o
LFA_CORE_OBJ  = $(OBJ_DIR)/lfa_core.o

INTERACTIVE_BIN = lfa
LFA_CORE_BIN    = $(BIN_DIR)/lfa_core

# Usa o Python do venv local, se existir (criado com Python 3.15+ e Tk 9.1).
# Fallback para python3 do sistema apenas se não houver venv.
PYTHON ?= $(shell test -x .venv/bin/python && echo .venv/bin/python || echo python3)

.PHONY: all clean run gui gui-deps

# "make" / "make all": compila ambos os binários
all: $(INTERACTIVE_BIN) $(LFA_CORE_BIN)

# CLI interativo (backend antigo, formato .af e menu)
$(INTERACTIVE_BIN): $(COMMON_OBJS) $(MAIN_OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

# CLI JSON (backend para a GUI em Python)
$(LFA_CORE_BIN): $(COMMON_OBJS) $(LFA_CORE_OBJ) | $(BIN_DIR) $(OUT_DIR)
	$(CC) $(CFLAGS) -o $@ $(COMMON_OBJS) $(LFA_CORE_OBJ) $(LDFLAGS)
	@echo "-> Binário gerado: $@"

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c | $(OBJ_DIR)
	$(CC) $(CFLAGS) -c -o $@ $<

$(OBJ_DIR):
	mkdir -p $(OBJ_DIR)

$(BIN_DIR):
	mkdir -p $(BIN_DIR)

$(OUT_DIR):
	mkdir -p $(OUT_DIR)

# Sobe a GUI (exige $(LFA_CORE_BIN) compilado)
run gui: $(LFA_CORE_BIN)
	$(PYTHON) $(SRC_DIR)/gui/main.py

gui-deps:
	$(PYTHON) -m pip install -r requirements.txt

clean:
	rm -rf $(OBJ_DIR) $(INTERACTIVE_BIN) $(LFA_CORE_BIN)
