//
// Created by miguel on 09/12/2026.
//

#ifndef CENTRAL_H
#define CENTRAL_H

#include <pthread.h>
#include "../estruturas.h"

struct DadosCentral;

typedef struct{
    struct DadosCentral* pdados;
    int idx_array_estafetas;
    int aceite;
} DadosThreadEstafeta;


typedef struct DadosCentral{
    // VARS DE INFORMACAO ################################
    Pedido pedidos[TAM_ARRAY_PEDIDOS];
    Estafeta estafetas[TAM_ARRAY_ESTAFETAS];
    InfoPedidos info_pedidos;

    // VARS DE CONFIGS
    int prazo_aceitacao_pedido;
    int max_estafetas;

    // VARDS CONTROLO
    int encerra;

    // CENTRAL_PIPE
    int fd_central_pipe;

    // TARIFADOR
    pid_t pid_tarifador;
    int fd_envio_tarifador;
    int fd_rececao_tarifador;

    // MUTEXES
    pthread_mutex_t* mutex;

    // THREADS DOS ESTAFETAS
    pthread_t th_estafetas[TAM_ARRAY_ESTAFETAS];
    DadosThreadEstafeta td_estafetas[TAM_ARRAY_ESTAFETAS];
} DadosCentral;


void configuracaoCentral( DadosCentral* dados_glob, int argc, char** argv );
void mostraStats( DadosCentral* dados_glob );
void mostraEstafetas( DadosCentral* dados_glob );
void mostraPedidos( DadosCentral* dados_glob );

#endif //CENTRAL_H
