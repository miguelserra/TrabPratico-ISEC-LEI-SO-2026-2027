//
// Created by miguel on 08/12/2026.
//


#include "central_estafetas.h"
#include "../commonfuncs.h"

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

void* atendeEstafeta( void* pvoid_dados ) {
    //
    DadosThreadEstafeta* pdados_thread = pvoid_dados;
    DadosCentral* pdados = pdados_thread->pdados;
    int nbytes;


    //VARS LOCAIS - PROTEGER DA PARTILHA!
    char pipe_estafeta_escreve[TAM_NOME_FIFO];
    char pipe_estafeta_le[TAM_NOME_FIFO];
    char username[TAM_USERNAME];
    int id_estafeta;
    int estado_pedido;
    int estaf_sai_ordeiramente = 0;
    int res;


    pthread_mutex_lock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$

    int idx = pdados_thread->idx_array_estafetas;
    Estafeta* estafeta = &pdados->estafetas[idx];

    strcpy( pipe_estafeta_escreve, estafeta->pipe_escreve );
    strcpy( pipe_estafeta_le, estafeta->pipe_le );
    strcpy( username, estafeta->username );
    id_estafeta = estafeta->id_estafeta;

    pthread_mutex_unlock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$


    // ABRE OS NAMED PIPES DO ESTAFETA #############################################################################

    //escreve onde estafeta lê
    int fd_estafeta_le = open( pipe_estafeta_le,O_WRONLY );
    if ( fd_estafeta_le == -1 ) {
        perror( "[FALHA NO PROGRAMA] Erro na abertura do Named Pipe CENTRAL-->ESTAFETA para escrita\n" );

        pthread_mutex_lock( pdados->mutex ); //&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&
        estafeta->estado = EST_SAIU;
        pthread_mutex_unlock( pdados->mutex ); //&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&

        pthread_exit( NULL );
    }

    // CONFIRMA REGISTO
    MsgConfirmaRegisto msg_aceitacao_registo = {0};;
    strcpy( msg_aceitacao_registo.tipo, TMSG_CEN_REG );
    strcpy( msg_aceitacao_registo.username, username );
    msg_aceitacao_registo.aceite = REG_ACEITE;

    nbytes = write( fd_estafeta_le, &msg_aceitacao_registo, sizeof( MsgConfirmaRegisto ) );
    if ( nbytes <= 0 ) {
        fprintf( stderr, "[FALHA COMUNICACAO COM ESTAFETA] Falha na rececao de pedido de registo do ESTAFETA ID: %d\n", id_estafeta );

        close( fd_estafeta_le );

        pthread_mutex_lock( pdados->mutex ); //&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&
        estafeta->estado = EST_SAIU;
        pthread_mutex_unlock( pdados->mutex ); //&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&

        pthread_exit( NULL );
    }

    //lê onde estafeta escrreve
    int fd_estafeta_escreve = open( pipe_estafeta_escreve, O_RDONLY );
    if ( fd_estafeta_escreve == -1 ) {
        perror( "[FALHA NO PROGRAMA] Erro na abertura do Named Pipe ESTAFETA-->CENTRAL para leitura\n" );

        close( fd_estafeta_le );

        pthread_mutex_lock( pdados->mutex ); //&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&
        estafeta->estado = EST_SAIU;
        pthread_mutex_unlock( pdados->mutex ); //&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&&

        pthread_exit( NULL );
    }

    pthread_mutex_lock( pdados->mutex );
    estafeta->fd_estafeta_le = fd_estafeta_le;
    pthread_mutex_unlock( pdados->mutex );


    // INFORMA O ESTAFETA DOS PEDIDOS POR ATRIBUIR
    for ( int i = 0; i < TAM_ARRAY_PEDIDOS; ++i ) {
        //lê dados partilhados
        pthread_mutex_lock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$
        estado_pedido = pdados->pedidos[i].estado;
        Pedido pedido = pdados->pedidos[i];
        pthread_mutex_unlock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$

        if ( estado_pedido == PDD_POR_ATRIBUIR ) {
            MsgAnuncioPedido msg_anuncio;
            strcpy( msg_anuncio.tipo, TMSG_ANUNCIO );
            strcpy( msg_anuncio.username, username );
            msg_anuncio.pedido = pedido;

            nbytes = write( fd_estafeta_le, &msg_anuncio, sizeof( MsgAnuncioPedido ) );
            if ( nbytes <= 0 ) {
                fprintf( stderr, "[FALHA COMUNICACAO COM ESTAFETA] Falha no anuncio do pedido ID: %d\n", pedido.id );

                pthread_mutex_lock( pdados->mutex );
                estafeta->fd_estafeta_le = -1;
                estafeta->estado = EST_SAIU;
                pthread_mutex_unlock( pdados->mutex );

                close( fd_estafeta_le );
                close( fd_estafeta_escreve );

                pthread_exit( NULL );
            }
        }
    }


    // LOOP ATENDIMENTO ESTAFETA
    while ( 1 ) {
        //--------------------------------------------------------------------------------------------------------
        // leitura do tipo de mensagem que esta no pipe
        char tipo_msg[TAM_TIPO];
        res = recebeBytes( fd_estafeta_escreve, tipo_msg, TAM_TIPO );
        if ( res ) {
            fprintf( stderr, "[FALHA LEITURA MSG ESTAFETA %d] Problema a receber mensagem", id_estafeta );
            break;
        }

        // --------------------------------------------------------------------------------------------------------
        // RECEBE MSG DESREGISTO
        if ( strncmp( tipo_msg, TMSG_EST_UNREG, TAM_TIPO ) == 0 ) {
            MsgEstafDesregisto msg;
            res = recebeCorpoMsg( fd_estafeta_escreve, tipo_msg, &msg, sizeof(msg) );
            if ( res ) {
                fprintf( stderr, "[FALHA LEITURA MSG ESTAFETA %d] Falha na leitura do corpo da mensagem de DESREGISTO", id_estafeta );
                break;
            }

            estaf_sai_ordeiramente = 1;
            break;
        }
        // --------------------------------------------------------------------------------------------------------
        // RECEBE MSG ACEITACAO DE PEDIDO
        else if ( strncmp( tipo_msg, TMSG_EST_ACEITA, TAM_TIPO ) == 0 ) {
            //
            int pedido_foi_atribuido = 0;
            estado_pedido = -1;

            MsgEstafAceitaPedido msg_estaf_aceita;
            res = recebeCorpoMsg( fd_estafeta_escreve, tipo_msg, &msg_estaf_aceita, sizeof(msg_estaf_aceita) );
            if ( res ) {
                fprintf( stderr, "[FALHA LEITURA MSG ESTAFETA %d] Falha na leitura do corpo da mensagem de ACEITACAO", id_estafeta );
                break;
            }

            pthread_mutex_lock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$
            for ( int i = 0; i < TAM_ARRAY_PEDIDOS; ++i ) {
                if ( pdados->pedidos[i].id == msg_estaf_aceita.id_pedido ) {
                    estado_pedido = pdados->pedidos[i].estado;

                    if ( estado_pedido == PDD_POR_ATRIBUIR && pdados->pedidos[i].t_expiracao < time( NULL ) ) {
                        //
                        pdados->pedidos[i].estado = PDD_EXPIRADO;
                        estado_pedido = PDD_EXPIRADO;

                        pdados->info_pedidos.expirados++;
                        pdados->info_pedidos.por_atribuir--;
                    }
                    else if ( estado_pedido == PDD_POR_ATRIBUIR && estafeta->estado == EST_LIVRE ) {
                        pedido_foi_atribuido = 1;

                        estafeta->ppedido_atribuido = &pdados->pedidos[i];
                        estafeta->estado = EST_OCUPADO;

                        pdados->pedidos[i].estado = PDD_EM_CURSO;
                        estado_pedido = PDD_EM_CURSO;

                        pdados->info_pedidos.por_atribuir--;
                        pdados->info_pedidos.atribuidos++;
                    }
                    break;
                }
            }
            pthread_mutex_unlock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$


            MsgAtribuiPedido msg_atribuicao_pedido = {0};
            strcpy( msg_atribuicao_pedido.tipo, TMSG_CEN_ATRIBUI );
            strcpy( msg_atribuicao_pedido.username, username );
            msg_atribuicao_pedido.id_pedido = msg_estaf_aceita.id_pedido;
            msg_atribuicao_pedido.atribuido = pedido_foi_atribuido;
            msg_atribuicao_pedido.estado_pedido = estado_pedido;
            int tam_msg = sizeof(msg_atribuicao_pedido);
            if ( write( fd_estafeta_le, &msg_atribuicao_pedido, tam_msg ) != tam_msg ) {
                fprintf( stderr, "[FALHA ENVIO MSG ESTAFETA %d] ESTAFETA nao recebeu a notificacao de ATRIBUICAO do PEDIDO\n", id_estafeta );
                break;
            }
        }
        // --------------------------------------------------------------------------------------------------------
        // RECEBE MSG DE CONCLUSAO DE ENTREGA
        else if ( strncmp( tipo_msg, TMSG_EST_CONCLUI, TAM_TIPO ) == 0 ) {
            //
            MsgEstafEntregaConcluida msg_entrega_concluida;
            res = recebeCorpoMsg( fd_estafeta_escreve, tipo_msg, &msg_entrega_concluida, sizeof(msg_entrega_concluida) );
            if ( res ) {
                fprintf( stderr, "[FALHA LEITURA MSG ESTAFETA %d] Falha na leitura do corpo da mensagem de CONCLUSAO DE ENTREGA", id_estafeta );
                break;
            }
            else {
                pthread_mutex_lock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$
                if ( estafeta->ppedido_atribuido != NULL ) {
                    float ganhou = estafeta->ppedido_atribuido->tarifa;
                    estafeta->ganhos_acumulados += ganhou;
                    estafeta->entregas_concluidas++;
                    pdados->info_pedidos.valor_total_entregas += ganhou;
                    pdados->info_pedidos.concluidos++;

                    estafeta->ppedido_atribuido->estado = PDD_CONCLUIDO;
                    estafeta->ppedido_atribuido = NULL;
                    estafeta->estado = EST_LIVRE;
                }
                pthread_mutex_unlock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$
            }
        }
        // --------------------------------------------------------------------------------------------------------
        // PEDIDO DE ESTADO DO ESTAFETA
        else if ( strncmp( tipo_msg, TMSG_EST_ESTADO, TAM_TIPO ) == 0 ) {
            //
            MsgEstafPedeEstado msg_pede_estado;
            res = recebeCorpoMsg( fd_estafeta_escreve, tipo_msg, &msg_pede_estado, sizeof(msg_pede_estado) );
            if ( res ) {
                fprintf( stderr, "[FALHA LEITURA MSG ESTAFETA %d] Falha na leitura do corpo da mensagem de PEDIDO DE ESTADO", id_estafeta );
                break;
            }
            else {
                MsgInfoEstado msg_info_estado = {0};

                strcpy( msg_info_estado.tipo, TMSG_CEN_ESTADO );
                strcpy( msg_info_estado.username, username );
                pthread_mutex_lock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$

                msg_info_estado.ocupado =   estafeta->estado == EST_OCUPADO;

                if ( estafeta->ppedido_atribuido != NULL ) {
                    msg_info_estado.pedido = *estafeta->ppedido_atribuido;
                }
                pthread_mutex_unlock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$


                int tam_msg = sizeof(msg_info_estado);
                if ( write( fd_estafeta_le, &msg_info_estado, tam_msg ) != tam_msg ) {
                    fprintf( stderr, "[FALHA ENVIO MSG ESTAFETA %d] ESTAFETA nao recebeu a INFO DE ESTADO\n", id_estafeta );
                    break;
                }
            }
        }
        // --------------------------------------------------------------------------------------------------------
        // PEDIDO DE GANHOS DO ESTAFETA
        else if ( strncmp( tipo_msg, TMSG_EST_GANHOS, TAM_TIPO ) == 0 ) {
            //
            MsgEstafInfoGanhos msg_pede_ganhos;
            res = recebeCorpoMsg( fd_estafeta_escreve, tipo_msg, &msg_pede_ganhos, sizeof(msg_pede_ganhos) );
            if ( res ) {
                fprintf( stderr, "[FALHA LEITURA MSG ESTAFETA %d] Falha na leitura do corpo da mensagem de PEDIDO DE GANHOS", id_estafeta );
                break;
            }
            else {
                MsgInfoGanhos msg_info_ganhos;

                strcpy( msg_info_ganhos.tipo, TMSG_CEN_GANHOS );
                strcpy( msg_info_ganhos.username, username );

                pthread_mutex_lock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$
                msg_info_ganhos.entregas_concluidas = estafeta->entregas_concluidas;
                msg_info_ganhos.ganhos_acumulados = estafeta->ganhos_acumulados;
                pthread_mutex_unlock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$

                int tam_msg = sizeof(msg_info_ganhos);
                if ( write( fd_estafeta_le, &msg_info_ganhos, tam_msg ) != tam_msg ) {
                    fprintf( stderr, "[FALHA ENVIO MSG ESTAFETA %d] ESTAFETA nao recebeu a INFO DE GANHOS\n", id_estafeta );
                    break;
                }
            }
        }
    }


    // ENCERRAMENTO DOS PIPES
    pthread_mutex_lock( pdados->mutex );
    estafeta->fd_estafeta_le = -1;
    pthread_mutex_unlock( pdados->mutex );
    close( fd_estafeta_le );
    close( fd_estafeta_escreve );
    unlink( pipe_estafeta_le );
    unlink( pipe_estafeta_escreve );

    // FIM DA THREAD
    pthread_mutex_lock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$

    if ( estafeta->ppedido_atribuido != NULL ) {
        if ( estaf_sai_ordeiramente ) {
            estafeta->ppedido_atribuido->estado = PDD_POR_ATRIBUIR;
            estafeta->ppedido_atribuido->t_expiracao = time( NULL ) + pdados->prazo_aceitacao_pedido;
            pdados->info_pedidos.por_atribuir++;
        }
        else {
            estafeta->ppedido_atribuido->estado = PDD_PERDIDO;
            pdados->info_pedidos.perdidos++;
        }

        estafeta->ppedido_atribuido = NULL;
    }

    estafeta->estado = EST_SAIU;
    pthread_mutex_unlock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$

    pthread_exit( NULL );
}
