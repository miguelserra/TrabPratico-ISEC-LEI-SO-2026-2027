//
// Created by miguel on 08/12/2026.
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "central_gestao_pedidos.h"
#include "central_tarifador.h"

int criaPedido( DadosCentral* dados_glob, char* args, int id_pedido ) {
    char origem[TAM_NOME_LUGAR];
    char destino[TAM_NOME_LUGAR];
    char buffer[TAM_MAX_STR];
    float peso;
    float distancia;
    float tarifa;

    dados_glob->stats_pedidos.recebidos++;

    // VERIFICA SE PODE ACEITAR PEDIDOS
    if ( dados_glob->stats_pedidos.por_atribuir + dados_glob->stats_pedidos.atribuidos == TAM_ARRAY_PEDIDOS ) {
        fprintf( stderr, "[GESTOR DE PEDIDOS] PEDIDO RECUSADO: atingido o limite maximo de pedidos ativos.\n" );
        return EXIT_FAILURE;
    }

    // LE E VALIDA ARGUMENTOS
    if ( sscanf( args, "%14s %14s %f %[^\n]", origem, destino, &peso, buffer ) != 3 ) {
        fprintf( stderr, "[GESTOR DE PEDIDOS] PEDIDO ANULADO: Erro no comando pedido -> formato: pedido <origem> <destino> <peso>.\n" );
        return EXIT_FAILURE;
    }

    if ( calculaTarifa( dados_glob, args, &distancia, &tarifa ) == EXIT_FAILURE ) {
        return EXIT_FAILURE;
    }

    for ( int i = 0; i < TAM_ARRAY_PEDIDOS; ++i ) {
        /*CODIFICACAO ESTADOS DOS PEDIDOS */
        //   #define CONCLUIDO 0    <  POR_ATRIBUIR -> slot livre
        //   #define EXPIRADO 1     <  POR_ATRIBUIR -> slot livre
        //   #define PERDIDO 2      <  POR_ATRIBUIR -> slot livre
        //   #define POR_ATRIBUIR 3  >>>---+-------+
        //   #define EM_CURSO 4            |       |
        //                                 v       v
        if ( dados_glob->pedidos[i].estado < POR_ATRIBUIR ) {
            // estado < POR_ATRIBUIR -> pedidos terminados/expirados

            dados_glob->pedidos[i].estado = POR_ATRIBUIR;
            dados_glob->pedidos[i].id = id_pedido;
            dados_glob->pedidos[i].distancia = distancia;
            dados_glob->pedidos[i].tarifa = tarifa;
            dados_glob->pedidos[i].peso = peso;
            dados_glob->pedidos[i].t_expira = time( NULL ) + dados_glob->prazoaceita;
            strncpy( dados_glob->pedidos[i].origem, origem, TAM_NOME_LUGAR );
            strncpy( dados_glob->pedidos[i].destino, destino, TAM_NOME_LUGAR );

            dados_glob->stats_pedidos.por_atribuir++;
            return EXIT_SUCCESS;
        }
    }

    return EXIT_FAILURE;
}
