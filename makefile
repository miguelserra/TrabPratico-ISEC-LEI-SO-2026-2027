CC = gcc
CFLAGS = -Wall -Wextra -g -pthread



all: central estafeta gerador




run_central: central
	source ./config_env_vars.sh && ./central

run_estafeta: estafeta
	source ./config_env_vars.sh && ./estafeta $(USERNAME)

run_gerador: gerador
	source ./config_env_vars.sh && ./gerador $(USERNAME)




central: central.o central_atendimento.o central_estafetas.o central_manutencao.o \
         central_estafetas.o central_tarifador.o commonfuncs.o
	$(CC) $(CFLAGS) central.o central_atendimento.o central_manutencao.o \
	central_estafetas.o central_tarifador.o commonfuncs.o -o central

central.o: central_files/central.c central_files/central.h estruturas.h
	$(CC) $(CFLAGS) -c central_files/central.c

central_atendimento.o: central_files/central_atendimento.c central_files/central_atendimento.h central_files/central.h estruturas.h
	$(CC) $(CFLAGS) -c central_files/central_atendimento.c

central_manutencao.o: central_files/central_manutencao.c central_files/central_manutencao.h central_files/central.h estruturas.h
	$(CC) $(CFLAGS) -c central_files/central_manutencao.c

central_estafetas.o: central_files/central_estafetas.c central_files/central_estafetas.h central_files/central.h estruturas.h commonfuncs.h
	$(CC) $(CFLAGS) -c central_files/central_estafetas.c

central_tarifador.o: central_files/central_tarifador.c central_files/central_tarifador.h central_files/central.h estruturas.h
	$(CC) $(CFLAGS) -c central_files/central_tarifador.c



estafeta: estafeta.o commonfuncs.o
	$(CC) $(CFLAGS) estafeta.o commonfuncs.o -o estafeta

estafeta.o: estafeta.c estruturas.h commonfuncs.h
	$(CC) $(CFLAGS) -c estafeta.c


gerador: gerador.o
	$(CC) $(CFLAGS) estafeta.o commonfuncs.o -o estafeta

gerador.o: gerador.c estruturas.h
	$(CC) $(CFLAGS) -c estafeta.c



commonfuncs.o: commonfuncs.c commonfuncs.h estruturas.h
	$(CC) $(CFLAGS) -c commonfuncs.c




clean:
	rm -f *.o central estafeta gerador

.PHONY: all run_central run_estafeta clean