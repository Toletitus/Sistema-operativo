CC ?= gcc
CFLAGS ?= -std=gnu11 -Wall -Wextra -O2
BIN = bin

.PHONY: all clean

all: $(BIN)/Cliente $(BIN)/Servidor

$(BIN):
	mkdir -p $(BIN)

$(BIN)/Cliente: ejercicio1/Cliente.c | $(BIN)
	$(CC) $(CFLAGS) $< -o $@

$(BIN)/Servidor: ejercicio1/Servidor.c | $(BIN)
	$(CC) $(CFLAGS) $< -o $@

clean:
	rm -rf $(BIN)
