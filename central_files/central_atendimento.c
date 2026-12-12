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
#include "central_estafetas.h"
#include "../commonfuncs.h"
#include "central_tarifador.h"


int iniciaCentralPipe( DadosCentral* pdados ) {
    // LE VAR AMBIENTE CENTRAL_PIPE
    char* nome_pipe_central = getenv( "CENTRAL_PIPE" );

    if ( nome_pipe_central == NULL || strlen( nome_pipe_central ) == 0 ) {
        fprintf( stderr, "[FALHA NO PROGRAMA] Variavel CENTRAL_PIPE nao definida\n" );
        return EXIT_FAILURE;
    }


    //VERIFICA EXISTENCIA DE NAMED PIPE CENTRAL_PIPE -> INDICIA UMA CENTRAL EM FUNCIONAMENTO
    if ( access( nome_pipe_central, F_OK ) == 0 ) {
        fprintf( stderr, "[FALHA NO PROGRAMA] Uma CENTRAL ja se encontra em execucao. A terminar...\n" );
        exit( EXIT_FAILURE );
    }

    if ( mkfifo( nome_pipe_central, 0666 ) == -1 ) {
        if ( errno == EEXIST ) {
            fprintf( stderr, "[FALHA NO PROGRAMA] Uma CENTRAL ja se encontra em execucao. A terminar...\n" );
        }
        else {
            perror( "[FALHA NO PROGRAMA] Erro na criacao do Named Pipe CENTRAL_PIPE. A terminar...\n" );
        }
        exit( EXIT_FAILURE );
    }

    int fd = open( nome_pipe_central, O_RDWR );
    if ( fd == -1 ) {
        perror( "[FALHA NO PROGRAMA] Erro na abertura para leitura do Named Pipe CENTRAL_PIPE\n" );
        unlink( nome_pipe_central );
        exit( EXIT_FAILURE );
    }

    pdados->fd_central_pipe = fd;

    return EXIT_SUCCESS;
}

//##########################################################################################################################

void encerraCentralPipe( DadosCentral* pdados ) {
    char* nome_pipe_central = getenv( "CENTRAL_PIPE" );
    close( pdados->fd_central_pipe );
    if ( nome_pipe_central != NULL ) { unlink( nome_pipe_central ); }
}

//##########################################################################################################################
//##########################################################################################################################
//##########################################################################################################################

void* atendimentoCentral( void* pvoid_dados ) {
    // via CENTRAL_PIPE
    DadosCentral* pdados = pvoid_dados;
    int res;
    int fd_central_pipe;

    while ( 1 ) {
        pthread_mutex_lock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$

        if ( pdados->encerra ) {
            pthread_mutex_unlock( pdados->mutex ); //$$$$$$$$$$
            break;
        }

        fd_central_pipe = pdados->fd_central_pipe;

        pthread_mutex_unlock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$

        // leitura do tipo de mensagem que esta no pipe
        char tipo_msg[TAM_TIPO];
        res = recebeBytes( fd_central_pipe, tipo_msg, TAM_TIPO );
        if ( res ) {
            fprintf( stderr, "[FALHA LEITURA DE MSG] Problema a receber mensagem proveniente de GERADOR" );
            continue;
        }

        // PARA ENCERRAR
        if ( strncmp( tipo_msg, TMSG_CEN_ACORDA, TAM_TIPO ) == 0 ) {
            break;
        }


        // --------------------------------------------------------------------------------------------------------
        // RECEBE MSG PEDIDO
        if ( strncmp( tipo_msg, TMSG_PEDIDO, TAM_TIPO ) == 0 ) {
            //central confirma registo
            MsgPedido msg;
            res = recebeCorpoMsg( fd_central_pipe, tipo_msg, &msg, sizeof(msg) );
            if ( res ) {
                fprintf( stderr, "[FALHA LEITURA DE MSG] Falha na leitura do corpo da mensagem de PEDIDO por GERADOR" );
            }
            else {
                registaPedido( pdados, &msg );
            }
        }

        // --------------------------------------------------------------------------------------------------------
        // RECEBE MSG PEDIDO REGISTO ESTAFETA
        else if ( strncmp( tipo_msg, TMSG_EST_REG, TAM_TIPO ) == 0 ) {
            //central confirma registo
            MsgEstafRegisto msg;
            res = recebeCorpoMsg( fd_central_pipe, tipo_msg, &msg, sizeof(msg) );
            if ( res ) {
                fprintf( stderr, "[FALHA LEITURA DE MSG] Falha na leitura do corpo da mensagem de REGISTO por ESTAFETA" );
            }
            else {
                res = registaEstafeta( pdados, &msg );
            }

            //%%%%%  É NECESSARIO O PIPE DO ESTAFETA RECEBER LOGO TODOS OS PEDIDOS POR ATRIBUIR  %%%%%%%%%%%%%
        }
    }

    pthread_exit( NULL );
}


int registaPedido( DadosCentral* pdados, MsgPedido* pmsg ) {
    //
    int id_pedido;
    char origem[TAM_NOME_LUGAR];
    char destino[TAM_NOME_LUGAR];
    float peso;
    float distancia;
    float tarifa;
    char buffer[TAM_MAX_STR];

    int estado;

    //lê dados partilhados
    pthread_mutex_lock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$
    pdados->info_pedidos.recebidos++;
    int por_atribuir = pdados->info_pedidos.por_atribuir;
    pthread_mutex_unlock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$

    // VERIFICA SE PODE ACEITAR PEDIDOS

    if ( por_atribuir >= MAX_PEDIDOS_POR_ATRIBUIR ) {
        fprintf( stderr, "[ATENDIMENTO CENTRAL] PEDIDO RECUSADO: atingido o limite maximo de pedidos por atribuir\n" );
        return 1;
    }

    // LE O CORPO DA MSG PEDIDO E VALIDA ARGUMENTOS
    if ( sscanf( pmsg->corpo, "%d %15s %15s %f %[^\n]", &id_pedido, origem, destino, &peso, buffer ) != 4 ) {
        fprintf( stderr, "[ATENDIMENTO CENTRAL] PEDIDO RECUSADO: Formato invadido do corpo da mensagem do pedido\n" );
        return 1;
    }

    // PEDE AO TARIFADOR A DISTANCIA E A TARIFA
    sprintf( buffer, "%s %s %f", origem, destino, peso );
    if ( calculaTarifa( pdados, buffer, &distancia, &tarifa, 0 ) == EXIT_FAILURE ) {
        return 1;
    }

    //coloca pedido numa posicao livre
    for ( int i = 0; i < TAM_ARRAY_PEDIDOS; ++i ) {
        //lê dados partilhados
        pthread_mutex_lock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$
        estado = pdados->pedidos[i].estado;
        pthread_mutex_unlock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$
        /*CODIFICACAO ESTADOS DOS PEDIDOS */
        //   #define PDD_CONCLUIDO 0        <  PDD_POR_ATRIBUIR -> slot livre
        //   #define PDD_EXPIRADO 1         <  PDD_POR_ATRIBUIR -> slot livre
        //   #define PDD_PERDIDO 2          <  PDD_POR_ATRIBUIR -> slot livre
        //   #define PDD_POR_ATRIBUIR 3     =  PDD_POR_ATRIBUIR-> slot ocupada
        //   #define PDD_EM_CURSO 4         >  PDD_POR_ATRIBUIR-> slot ocupada

        if ( estado < PDD_POR_ATRIBUIR ) {
            //atribui a dados partilhados
            pthread_mutex_lock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$

            if ( pdados->info_pedidos.por_atribuir >= MAX_PEDIDOS_POR_ATRIBUIR ) {
                pthread_mutex_unlock( pdados->mutex );  //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$
                fprintf( stderr, "[ATENDIMENTO CENTRAL] PEDIDO RECUSADO: atingido limite de pedidos por atribuir\n" );
                return 1;
            }

            pdados->pedidos[i] = (Pedido){0};

            pdados->pedidos[i].estado = PDD_POR_ATRIBUIR;
            pdados->pedidos[i].id = id_pedido;
            pdados->pedidos[i].distancia = distancia;
            pdados->pedidos[i].tarifa = tarifa;
            pdados->pedidos[i].peso = peso;
            pdados->pedidos[i].t_expiracao = time( NULL ) + pdados->prazo_aceitacao_pedido;

            strncpy( pdados->pedidos[i].origem, origem, TAM_NOME_LUGAR );
            strncpy( pdados->pedidos[i].destino, destino, TAM_NOME_LUGAR );

            pdados->info_pedidos.por_atribuir++;

            Pedido pedido = pdados->pedidos[i];

            pthread_mutex_unlock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$

            anunciaPedido( pdados, &pedido );

            return 0;
        }
    }

    fprintf( stderr, "[ATENDIMENTO CENTRAL] PEDIDO RECUSADO: Sem espaco para novos pedidos\n" );
    return 1;
}

int registaEstafeta( DadosCentral* pdados, MsgEstafRegisto* pmsg ) {
    //
    //VERIFICA EXISTENCIA DE USERNAME
    int idx_estafeta_vago = -1;
    int res;

    pthread_mutex_lock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$

    for ( int i = 0; i < pdados->max_estafetas; ++i ) {
        if ( pdados->estafetas[i].estado == EST_LUGAR_VAGO ) {
            idx_estafeta_vago = i;
        }
        else if ( strcmp( pdados->estafetas[i].username, pmsg->username ) == 0 ) {
            pthread_mutex_unlock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$
            fprintf( stderr, "[ATENDIMENTO CENTRAL] REGISTO RECUSADO: USERNAME escolhido ja existe\n" );
            recusaRegistoEstafeta( pmsg, REG_USERNAME_DUP );
            return REG_USERNAME_DUP;
        }
    }
    //------> se lugar_estafeta_vago=-1 se mantiver a -1 após loop -> nao ha vagas
    // VERIFICA SE PODE ACEITAR ESTAFETAS
    if ( idx_estafeta_vago < 0 ) {
        pthread_mutex_unlock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$
        fprintf( stderr, "[ATENDIMENTO CENTRAL] REGISTO RECUSADO: sem vagas para novos ESTAFETAS\n" );
        recusaRegistoEstafeta( pmsg, REG_SEM_VAGAS );
        return REG_SEM_VAGAS;
    }

    // ATRIBUI LUGAR

    int idx = idx_estafeta_vago;

    pdados->estafetas[idx_estafeta_vago] = (Estafeta){0};

    pdados->estafetas[idx].fd_estafeta_le = -1; //inicia "invalido"

    strcpy( pdados->estafetas[idx_estafeta_vago].username, pmsg->username );
    pdados->estafetas[idx_estafeta_vago].id_estafeta = pmsg->id_estafeta;
    pdados->estafetas[idx_estafeta_vago].estado = EST_LIVRE;
    pdados->estafetas[idx_estafeta_vago].ppedido_atribuido = NULL;
    sprintf( pdados->estafetas[idx_estafeta_vago].pipe_le, ESTAF_PIPE_INP_TEMPL, pmsg->id_estafeta );
    sprintf( pdados->estafetas[idx_estafeta_vago].pipe_escreve, ESTAF_PIPE_OUT_TEMPL, pmsg->id_estafeta );

    // PREPARA DADOS DA THREAD
    pdados->td_estafetas[idx].pdados = pdados;
    pdados->td_estafetas[idx].idx_array_estafetas = idx;
    pdados->td_estafetas[idx].aceite = 1;

    // CRIA THREAD DO ESTAFETA
    res = pthread_create( &pdados->th_estafetas[idx], NULL, atendeEstafeta, &pdados->td_estafetas[idx] );

    if ( res != 0 ) {
        pdados->estafetas[idx] = (Estafeta){0};
        pthread_mutex_unlock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$
        fprintf( stderr, "[ATENDIMENTO CENTRAL] Erro na criacao da thread do ESTAFETA\n" );
        return -1;
    }

    pthread_mutex_unlock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$

    return REG_ACEITE;
}


void recusaRegistoEstafeta( MsgEstafRegisto* pmsg, int motivo_recusa ) {
    char nome_pipe[TAM_MAX_STR];

    sprintf( nome_pipe, ESTAF_PIPE_INP_TEMPL, pmsg->id_estafeta );

    int fd = open( nome_pipe, O_WRONLY );
    if ( fd == -1 ) {
        perror( "[ATENDIMENTO CENTRAL] Erro na abertura do pipe do ESTAFETA" );
        return;
    }

    MsgConfirmaRegisto msg_recusa_registo = {0};
    strcpy( msg_recusa_registo.tipo, TMSG_CEN_REG );
    strcpy( msg_recusa_registo.username, pmsg->username );
    msg_recusa_registo.aceite = motivo_recusa;

    if ( write( fd, &msg_recusa_registo, sizeof(msg_recusa_registo) ) != sizeof(msg_recusa_registo) ) {
        fprintf( stderr, "[ATENDIMENTO CENTRAL] Erro no envio da recusa de registo\n" );
    }

    close( fd );
}

void anunciaPedido( DadosCentral* pdados, Pedido* pedido ) {
    for ( int i = 0; i < TAM_ARRAY_ESTAFETAS; ++i ) {
        int fd = -1;
        MsgAnuncioPedido msg_anuncio = {0};

        pthread_mutex_lock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$

        if ( pdados->estafetas[i].estado == EST_LIVRE && pdados->estafetas[i].fd_estafeta_le != -1 ) {
            fd = pdados->estafetas[i].fd_estafeta_le;
            strcpy( msg_anuncio.tipo, TMSG_ANUNCIO );
            strcpy( msg_anuncio.username, pdados->estafetas[i].username );
            msg_anuncio.pedido = *pedido;
        }

        pthread_mutex_unlock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$

        if ( fd != -1 ) {
            int tam_msg = sizeof(msg_anuncio);

            if ( write( fd, &msg_anuncio, tam_msg ) != tam_msg ) {
                fprintf( stderr, "[FALHA COMUNICACAO COM ESTAFETA] Falha no anuncio do pedido ID: %d\n", msg_anuncio.pedido.id );
            }
        }
    }
}
