CC = gcc
CFLAGS = -Wall -Wextra -g -pthread

all: central estafeta commonfuncs

run_central: central
	source ./config_env_vars.sh && ./central

run_estafeta: estafeta
	source ./config_env_vars.sh && ./estafeta

central: central.o
	$(CC) central.o -o central

central.o: central.c estruturas.h
	$(CC) $(CFLAGS) -c central.c

estafeta: estafeta.o
	$(CC) estafeta.o -o estafeta

estafeta.o: estafeta.c estruturas.h
	$(CC) $(CFLAGS) -c estafeta.c

commonfuncs: commonfuncs.o
	$(CC) commonfuncs.o -o commonfuncs

commonfuncs.o: commonfuncs.c commonfuncs.h
	$(CC) $(CFLAGS) -c commonfuncs.c


clean:
	rm -f *.o central estafeta commonfuncs

.PHONY: all run_central run_estafeta clean

