//
// Created by miguel on 09/12/2026.
//

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/stat.h>
#include <string.h>

#include "central_atendimento.h"
#include "../commonfuncs.h"
#include "central_tarifador.h"


void *atendimentoCentral( void *pvoid_dados ) {
    // via CENTRAL_PIPE
    DadosCentral *pdados = pvoid_dados;
    int res;

    while ( pdados->encerra == 0 ) {
        // leitura do tipo de mensagem que esta no pipe
        char tipo_msg[TAM_TIPO];
        res = recebeBytes( pdados->fd_central_pipe, tipo_msg, TAM_TIPO );
        if ( res ) {
            fprintf( stderr, "[FALHA LEITURA DE MSG] Problema a receber mensagem proveniente de GERADOR" );
            continue;
        }

        // --------------------------------------------------------------------------------------------------------
        // RECEBE MSG PEDIDO
        if ( strncmp( tipo_msg, TMSG_PEDIDO, TAM_TIPO ) == 0 ) {
            //central confirma registo
            MsgPedido msg;
            res = recebeCorpoMsg( pdados->fd_central_pipe, tipo_msg, &msg, sizeof(msg) );
            avisaFalhaCentralPipe( res );
            if ( res ) {
                fprintf( stderr, "[FALHA LEITURA DE MSG] Falha na leitura do corpo da mensagem de PEDIDO por GERADOR" );
                continue;
            }
            registaPedido( pdados, &msg );
            continue;
        }

        // --------------------------------------------------------------------------------------------------------
        // RECEBE MSG PEDIDO REGISTO ESTAFETA
        if ( strncmp( tipo_msg, TMSG_CEN_REG, TAM_TIPO ) == 0 ) {
            //central confirma registo
            MsgEstafRegisto msg;
            res = recebeCorpoMsg( pdados->fd_central_pipe, tipo_msg, &msg, sizeof(msg) );
            avisaFalhaCentralPipe( res );
            if ( res ) {
                fprintf( stderr, "[FALHA LEITURA DE MSG] Falha na leitura do corpo da mensagem de REGISTO por ESTAFETA" );
                continue;
            }
            registaEstafeta( pdados, &msg );
            continue;
            //%%%%%  É NECESSARIO O PIPE DO ESTAFETA RECEBER LOGO TODOS OS PEDIDOS POR ATRIBUIR  %%%%%%%%%%%%%
        }
    }

    pthread_exit( NULL );
}


int iniciaCentralPipe( DadosCentral *pdados ) {
    //VERIFICA EXISTENCIA DE NAMED PIPE CENTRAL_PIPE -> INDICIA UMA CENTRAL EM FUNCIONAMENTO
    if ( access( CENTRAL_PIPE, F_OK ) == 0 ) {
        fprintf( stderr, "[FALHA NO PROGRAMA] Uma CENTRAL ja se encontra em execucao. A terminar...\n" );
        exit( EXIT_FAILURE );
    }

    if ( mkfifo( CENTRAL_PIPE, 0666 ) == -1 ) {
        if ( errno == EEXIST ) {
            fprintf( stderr, "[FALHA NO PROGRAMA] Uma CENTRAL ja se encontra em execucao. A terminar...\n" );
        } else {
            perror( "[FALHA NO PROGRAMA] Erro na criacao do Named Pipe CENTRAL_PIPE. A terminar...\n" );
        }
        exit( EXIT_FAILURE );
    }

    int fd = open( CENTRAL_PIPE, O_RDWR );
    if ( fd == -1 ) {
        perror( "[FALHA NO PROGRAMA] Erro na abertura para leitura do Named Pipe CENTRAL_PIPE\n" );
        unlink( CENTRAL_PIPE );
        exit( EXIT_FAILURE );
    }

    pdados->fd_central_pipe = fd;

    return EXIT_SUCCESS;
}


void encerraCentralPipe( DadosCentral *pdados ) {
    close( pdados->fd_central_pipe );
    unlink( CENTRAL_PIPE );
}


int registaPedido( DadosCentral *pdados, MsgPedido *pmsg ) {
    //
    int id_pedido;
    char origem[TAM_NOME_LUGAR];
    char destino[TAM_NOME_LUGAR];
    float peso;
    float distancia;
    float tarifa;
    char buffer[TAM_MAX_STR];

    int estado;

    int total_pedidos_abertos = 0;
    pthread_mutex_lock( pdados->mutex );
    pdados->info_pedidos.recebidos++;
    total_pedidos_abertos = pdados->info_pedidos.por_atribuir + pdados->info_pedidos.atribuidos;
    pthread_mutex_unlock( pdados->mutex );

    // VERIFICA SE PODE ACEITAR PEDIDOS

    if ( total_pedidos_abertos == TAM_ARRAY_PEDIDOS ) {
        fprintf( stderr, "[ATENDIMENTO CENTRAL] PEDIDO RECUSADO: atingido o limite maximo de pedidos ativos\n" );
        return 1;
    }

    // LE O CORPO DA MSG PEDIDO E VALIDA ARGUMENTOS
    if ( sscanf( pmsg->corpo, "%4d %14s %14s %f %[^\n]", &id_pedido, origem, destino, &peso, buffer ) != 4 ) {
        fprintf( stderr, "[ATENDIMENTO CENTRAL] PEDIDO RECUSADO: Formato invadido do corpo da mensagem do pedido\n" );
        return 1;
    }

    // PEDE AO TARIFADOR A DISTANCIA E A TARIFA
    if ( calculaTarifa( pdados, pmsg->corpo, &distancia, &tarifa ) == EXIT_FAILURE ) {
        return 1;
    }

    //coloca pedido numa posicao livre
    for ( int i = 0; i < TAM_ARRAY_PEDIDOS; ++i ) {
        pthread_mutex_lock( pdados->mutex );
        estado = pdados->pedidos[i].estado;
        pthread_mutex_unlock( pdados->mutex );
        /*CODIFICACAO ESTADOS DOS PEDIDOS */
        //   #define CONCLUIDO 0        <  POR_ATRIBUIR -> slot livre
        //   #define EXPIRADO 1         <  POR_ATRIBUIR -> slot livre
        //   #define PERDIDO 2          <  POR_ATRIBUIR -> slot livre
        //   #define POR_ATRIBUIR 3     =  POR_ATRIBUIR-> slot ocupada
        //   #define EM_CURSO 4         >  POR_ATRIBUIR-> slot ocupada

        if ( estado < POR_ATRIBUIR ) {

            pthread_mutex_lock( pdados->mutex );

            pdados->pedidos[i].estado = POR_ATRIBUIR;
            pdados->pedidos[i].id = id_pedido;
            pdados->pedidos[i].distancia = distancia;
            pdados->pedidos[i].tarifa = tarifa;
            pdados->pedidos[i].peso = peso;
            pdados->pedidos[i].t_expira = time( NULL ) + pdados->prazo_aceitacao_pedido;

            strncpy( pdados->pedidos[i].origem, origem, TAM_NOME_LUGAR );
            strncpy( pdados->pedidos[i].destino, destino, TAM_NOME_LUGAR );

            pdados->info_pedidos.por_atribuir++;
            pthread_mutex_unlock( pdados->mutex );

            return 0;
        }
    }

    fprintf( stderr, "[ATENDIMENTO CENTRAL] PEDIDO RECUSADO: Sem espaco para novos pedidos\n" );
    return 1;
}

int registaEstafeta( DadosCentral *pdados, MsgEstafRegisto *pmsg ) {
    //
    //VERIFICA EXISTENCIA DE USERNAME
    int lugar_estafeta_vago = -1;
    for ( int i = 0; i < TAM_ARRAY_ESTAFETAS; ++i ) {
        pthread_mutex_lock( pdados->mutex );
        char *username_registado = pdados->estafetas[i].username;
        pthread_mutex_unlock( pdados->mutex );

        if ( strcmp( username_registado, pmsg->username ) == 0 ) {
            fprintf( stderr, "[ATENDIMENTO CENTRAL] REGISTO RECUSADO: USERNAME escolhido ja existe\n" );
            return 1;
        }

        pthread_mutex_lock( pdados->mutex );
        if ( pdados->estafetas[i].estado == LUGARVAGO ) {
            lugar_estafeta_vago = i;
        }
        pthread_mutex_unlock( pdados->mutex );
    }

    //------> se lugar_estafeta_vago=-1 se mantiver a -1 após loop -> nao ha vagas
    // VERIFICA SE PODE ACEITAR ESTAFETAS
    if ( lugar_estafeta_vago < 0 ) {
        fprintf( stderr, "[ATENDIMENTO CENTRAL] REGISTO RECUSADO: sem vagas para novos ESTAFETAS\n" );
        return 1;
    }

    // ATRIBUI LUGAR
    pthread_mutex_lock( pdados->mutex );

    strcpy( pdados->estafetas[lugar_estafeta_vago].username, pmsg->username );
    pdados->estafetas[lugar_estafeta_vago].id_estafeta = pmsg->id_estafeta;
    pdados->estafetas[lugar_estafeta_vago].estado = CALOIRO;
    pdados->estafetas[lugar_estafeta_vago].ppedido_atribuido = NULL;
    sprintf( pdados->estafetas[lugar_estafeta_vago].nome_pipe, ESTAFETA_PIPE_TEMPLATE, pmsg->id_estafeta );

    pthread_mutex_unlock( pdados->mutex );

    return 0;
}
