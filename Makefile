CC ?= gcc
CFLAGS ?= -std=gnu11 -Wall -Wextra -O2

.PHONY: all clean practica1 practica2 practica3

all: practica1 practica2 practica3

practica1:
	$(MAKE) -C practica1

practica2:
	$(MAKE) -C practica2

practica3:
	$(MAKE) -C practica3

clean:
	$(MAKE) -C practica1 clean
	$(MAKE) -C practica2 clean
	$(MAKE) -C practica3 clean
