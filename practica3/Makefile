CC ?= gcc
CFLAGS ?= -std=gnu11 -Wall -Wextra -O2
BIN = bin

.PHONY: all clean

all: $(BIN)/gestormemoria

$(BIN):
	mkdir -p $(BIN)

$(BIN)/gestormemoria: gestormemoria.c | $(BIN)
	$(CC) $(CFLAGS) $< -o $@

clean:
	rm -rf $(BIN)
