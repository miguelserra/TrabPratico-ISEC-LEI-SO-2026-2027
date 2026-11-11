CC = gcc
CFLAGS = -Wall -Wextra -g

all: central

run: central
	source ./config_env_vars.sh && ./central

central: central.o
	$(CC) central.o -o central

central.o: central.c estruturas.h
	# Isto e um comentario
	$(CC) $(CFLAGS) -c central.c

clean:
	rm -f *.o central

.PHONY: all run clean

