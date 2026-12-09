//
// Created by miguel on 09/12/2026.
//

#ifndef CENTRAL_H
#define CENTRAL_H

#include <pthread.h>
#include "../estruturas.h"

typedef struct{

    // VARS DE INFORMACAO ################################
    Pedido pedidos[TAM_ARRAY_PEDIDOS];
    Estafeta estafetas[TAM_ARRAY_ESTAFETAS];
    StatsDePedidos stats_pedidos;
    int num_estafetas;


    // VARS DE CONFIGS
    int prazoaceita;
    int maxestafetas;

    // VARDS CONTROLO
    int encerra;

    // FD CENTRAL_PIPE
    int fd_central_pipe;

    // PID e FD TARIFADOR
    pid_t pid_tarifador;
    int fd_envio_tarifador;
    int fd_rececao_tarifador;

    // MUTEXES
    pthread_mutex_t mutex;

} DadosCentral;

void printStats( DadosCentral* dados_glob );
void configCentral( DadosCentral* dados_glob, int argc, char** argv );

#endif //CENTRAL_H
