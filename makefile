CC = gcc
CFLAGS = -Wall -Wextra -g -pthread



all: central estafeta




run_central: central
	source ./config_env_vars.sh && ./central

run_estafeta: estafeta
	source ./config_env_vars.sh && ./estafeta $(USERNAME)





central: central.o central_gestor_pedidos.o central_housekeeper.o \
         central_pipe_estafeta.o central_pipe.o central_tarifador.o commonfuncs.o
	$(CC) $(CFLAGS) central.o central_gestor_pedidos.o central_housekeeper.o \
	central_pipe_estafeta.o central_pipe.o central_tarifador.o commonfuncs.o -o central

central.o: central_files/central.c central_files/central.h estruturas.h
	$(CC) $(CFLAGS) -c central_files/central.c

central_gestor_pedidos.o: central_files/central_gestao_pedidos.c central_files/central_gestao_pedidos.h central_files/central.h estruturas.h
	$(CC) $(CFLAGS) -c central_files/central_gestor_pedidos.c

central_housekeeper.o: central_files/central_housekeeper.c central_files/central_housekeeper.h central_files/central.h estruturas.h
	$(CC) $(CFLAGS) -c central_files/central_housekeeper.c

central_pipe_estafeta.o: central_files/central_pipe_estafeta.c central_files/central_pipe_estafeta.h central_files/central.h estruturas.h commonfuncs.h
	$(CC) $(CFLAGS) -c central_files/central_pipe_estafeta.c

central_pipe.o: central_files/central_pipe.c central_files/central_pipe.h central_files/central.h estruturas.h commonfuncs.h
	$(CC) $(CFLAGS) -c central_files/central_pipe.c

central_tarifador.o: central_files/central_tarifador.c central_files/central_tarifador.h central_files/central.h estruturas.h
	$(CC) $(CFLAGS) -c central_files/central_tarifador.c





estafeta: estafeta.o commonfuncs.o
	$(CC) $(CFLAGS) estafeta.o commonfuncs.o -o estafeta

estafeta.o: estafeta.c estruturas.h commonfuncs.h
	$(CC) $(CFLAGS) -c estafeta.c





commonfuncs.o: commonfuncs.c commonfuncs.h estruturas.h
	$(CC) $(CFLAGS) -c commonfuncs.c




clean:
	rm -f *.o central estafeta

.PHONY: all run_central run_estafeta clean