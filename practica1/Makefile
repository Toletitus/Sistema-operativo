CC ?= gcc
CFLAGS ?= -std=gnu11 -Wall -Wextra -O2
BIN = bin

.PHONY: all clean

all: $(BIN)/malla $(BIN)/ejec $(BIN)/hacha $(BIN)/hijos

$(BIN):
	mkdir -p $(BIN)

$(BIN)/malla: ejercicio1/malla.c | $(BIN)
	$(CC) $(CFLAGS) $< -o $@

$(BIN)/ejec: ejercicio1/ejec.c | $(BIN)
	$(CC) $(CFLAGS) $< -o $@

$(BIN)/hacha: ejercicio2/hacha.c | $(BIN)
	$(CC) $(CFLAGS) $< -o $@

$(BIN)/hijos: ejercicio3/hijos.c | $(BIN)
	$(CC) $(CFLAGS) $< -o $@

clean:
	rm -rf $(BIN)
