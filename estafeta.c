#include <errno.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <string.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/stat.h>

#include "estruturas.h"
#include "commonfuncs.h"

int encerra = 0;


int main( int argc, char** argv ) {
    // IMPRIME DE IMEDIATTO NA CONSOLA #################################################################################
    setbuf( stdout, NULL );

    // VARIAVEIS #######################################################################################################
    int ocupado = 0;
    int valor_da_entrega = 0;
    int ganhos = 0;
    int pid = getpid();
    int nbytes;
    char nome[TAM_USERNAME];

    int fd_reg_central_envio;
    int fd_estafeta2central;
    int fd_central2estafeta;


    // VERIFICA SE CENTRAL ESTA ONLINE (SE CENTRAL_PIPE EXISTE -> CENTRAL A CORRER)
    if ( access( CENTRAL_PIPE, F_OK ) != 0 ) {
        perror( "[FALHA COMUNICACAO COM CENTRAL] A CENTRAL nao esta' em execucao. Inicie o processo da CENTRAL e tente de novo\n" );
        exit( 0 );
    }

    /*
     * O ESTAFETA TAMBEM VAI LER VARS DE AMBIENTE!!!!!!! CENTRAL_PIPE, etc... ver central.c!!!
    */


    // LE ARGUMENTOS ###################################################################################################
    if ( argc != 2 ) {
        perror( "[FALHA NO PROGRAMA] Numero de argumentos passados e' invalido. Uso: './estafeta <nome_do_estafeta>'\n" );
        exit( EXIT_FAILURE );
    }
    strcpy( nome, argv[1] );

    // CRIA NAMED PIPE EXCLUSIVO SEND:CENTRAL-->RCV:ESTAFETA ####################################################
    char nome_pipe_rececao[TAM_MAX_STR];
    sprintf( nome_pipe_rececao, ESTAFETA_PIPE_TEMPLATE, pid, "IN" );
    if ( mkfifo( nome_pipe_rececao, 0666 ) == -1 ) {
        perror( "[FALHA NO PROGRAMA] Erro na criacao do Named Pipe CENTRAL-->ESTAFETA" );
        exit( EXIT_FAILURE );
    }


    // CRIA NAMED PIPE EXCLUSIVO SEND:ESTAFETA-->RCV:CENTRAL ####################################################
    char nome_pipe_envio[TAM_MAX_STR];
    sprintf( nome_pipe_envio, ESTAFETA_PIPE_TEMPLATE, pid, "OUT" );
    if ( mkfifo( nome_pipe_envio, 0666 ) == -1 ) {
        perror( "[FALHA NO PROGRAMA] Erro na criacao do Named Pipe ESTAFETA-->CENTRAL" );
        unlink( nome_pipe_rececao );
        exit( EXIT_FAILURE );
    }

    // ABRE O NAMED PIPE CENTRAL_PIPE PARA FAZER REGISTO DO ESTAFETA NA CENTRAL ########################################
    fd_reg_central_envio = open( CENTRAL_PIPE, O_WRONLY | O_NONBLOCK );
    if ( fd_reg_central_envio == -1 ) {
        perror( "[FALHA NO PROGRAMA] Erro na abertura para escrita do Named Pipe CENTRAL_PIPE" );
        unlink( nome_pipe_rececao );
        unlink( nome_pipe_envio );
        exit( EXIT_FAILURE );
    }

    // ENVIA A MENSAGEM DE REGISTO À CENTRAL E VERIFICA SE CENTRAL RECEBEU
    // PREPARA MSG DE REGISTO PARA ENVIAR À CENTRAL ####################################################################
    MsgEstafRegisto msg_registo;
    strcpy( msg_registo.tipo, TMSG_EST_REG );
    strcpy( msg_registo.username, nome );
    msg_registo.id_estafeta = pid;

    nbytes = write( fd_reg_central_envio, &msg_registo, sizeof( MsgEstafRegisto ) );

    if ( nbytes < 0 ) {
        fprintf( stderr, "[FALHA COMUNICACAO COM CENTRAL] CENTRAL nao recebeu o registo\n" );
        encerra = 1;
    }
    //se teve sucesso, missao cumprida e termina a comunicacao via este pipe
    close( fd_reg_central_envio );

    // ABRE O NAMED PIPE CENTRAL->ESTAFETA #############################################################################
    fd_central2estafeta = open( nome_pipe_rececao, O_RDONLY );

    // AGUARDA RESPOSTA DE ACEITACAO DO REGISTO DO ESTAFETA NA CENTRAL (BLOQUEANTE??) ##################################
    MsgEstafRegisto msg_aceitacao_registo;
    nbytes = read( fd_central2estafeta, &msg_aceitacao_registo, sizeof( MsgEstafRegisto ) );
    if ( nbytes <= 0 ) {
        fprintf( stderr, "[FALHA COMUNICACAO COM CENTRAL] Falha na rececao da aceitacao de registo de ESTAFETA pela CENTRAL\n" );
        encerra = 1; //salta while e encerra
    }
    else {
        if ( strcmp( msg_aceitacao_registo.username, nome ) == 0 ) {
            fprintf( stdout, "[SUCESSO] ESTAFETA registado com o USERNAME=%s e ID=%d pela CENTRAL\n", nome, pid );
        }
        else {
            fprintf( stderr, "[FALHOU REGISTO NA CENTRAL] USERNAME escolhido para ESTAFETA ja existe\n" );
            encerra = 1;
        }
    }


    // #################################################################################################################
    // SE O REGISTO TEVE SUCESSO, ESTAFETA INICIA INTERFACE DE COMANDOS + COMUNICAÇAO BIDIRECCIONAL COM A CENTRAL ######

    // ABRE O NAMED PIPE ESTAFETA->CENTRAL #############################################################################
    fd_estafeta2central = open( nome_pipe_envio, O_WRONLY );

    fd_set fdset;
    char comando[TAM_CMD];
    struct timeval timeval;
    int res;

    while ( !encerra ) {
        FD_ZERO( &fdset );
        FD_SET( STDIN_FILENO, &fdset );
        FD_SET( fd_central2estafeta, &fdset );
        timeval.tv_sec = 10;
        timeval.tv_usec = 0;

        res = select( fd_central2estafeta + 1, &fdset, NULL, NULL, &timeval );
        if ( res == -1 ) {
            fprintf( stderr, "[FALHA NO PROGRAMA] Erro no select" );
            break; //                                                                                       ««« SAI WHILE
        }


        // LE DO TECLADO
        if ( FD_ISSET( STDIN_FILENO, &fdset ) ) {
            comando[0] = '\0';
            int args_id_pedido; //unico argumento

            //input da consola
            char buffer[TAM_MAX_STR];
            buffer[0] = '\0';
            res = read( STDIN_FILENO, buffer, TAM_MAX_STR - 1 );
            if ( res <= 0 ) {
                fprintf( stderr, "[FALHA NO INPUT] Erro na leitura de comando" );
                continue;
            }
            buffer[nbytes] = '\0';
            char caracter_a_mais;
            res = sscanf( buffer, "%9s %d %c", comando, &args_id_pedido, &caracter_a_mais );

            // Comando "sai" -------------------------------------------------------------------------------------------
            if ( res == 1 && strcmp( comando, "sai" ) == 0 ) {
                MsgEstafDesregisto msg_saida_estafeta;
                strcpy( msg_saida_estafeta.tipo, TMSG_EST_UNREG );
                strcpy( msg_saida_estafeta.username, nome );

                if ( write( fd_estafeta2central, &msg_saida_estafeta, sizeof(msg_saida_estafeta) ) == -1 ) {
                    fprintf( stderr, "[FALHA COMUNICACAO COM CENTRAL] CENTRAL nao recebeu a notificacao de saida pelo ESTAFETA" );
                }
                else {
                    fprintf( stdout, "[SUCESSO] A CENTRAL foi informada da saida do ESTAFETA" );
                }
                break; //                                                                                   ««« SAI WHILE
            }

            // Comando "entrege" -------------------------------------------------------------------------------------------
            if ( res == 1 && strcmp( comando, "entregue" ) == 0 ) {
                MsgEstafEntregaConcluida msg_conclui_pedido;
                strcpy( msg_conclui_pedido.tipo, TMSG_EST_CONCLUI );
                strcpy( msg_conclui_pedido.username, nome );

                if ( write( fd_estafeta2central, &msg_conclui_pedido, sizeof(msg_conclui_pedido) ) == -1 ) {
                    fprintf( stderr, "[FALHA COMUNICACAO COM CENTRAL] CENTRAL nao recebeu a notificacao de entrega pelo ESTAFETA" );
                }
                else {
                    fprintf( stdout, "[SUCESSO] A CENTRAL foi informada da entrega do pedido em curso" );
                }
                continue;
            }


            // Comando "estado" -------------------------------------------------------------------------------------------
            if ( res == 1 && strcmp( comando, "estado" ) == 0 ) {
                MsgEstafPedeEstado msg_estado;
                strcpy( msg_estado.tipo, TMSG_EST_ESTADO );
                strcpy( msg_estado.username, nome );

                if ( write( fd_estafeta2central, &msg_estado, sizeof(msg_estado) ) == -1 ) {
                    fprintf( stderr, "[FALHA COMUNICACAO COM CENTRAL] CENTRAL nao recebeu a notificacao de entrega pelo ESTAFETA" );
                }
                else {
                    fprintf( stdout, "[SUCESSO] A CENTRAL foi informada do pedido de informacao estado" );
                }
                continue;
            }

            // Comando "ganhos" -------------------------------------------------------------------------------------------
            if ( res == 1 && strcmp( comando, "ganhos" ) == 0 ) {
                MsgEstafPedeGanhos msg_ganhos;
                strcpy( msg_ganhos.tipo, TMSG_EST_GANHOS );
                strcpy( msg_ganhos.username, nome );

                if ( write( fd_estafeta2central, &msg_ganhos, sizeof(msg_ganhos) ) == -1 ) {
                    fprintf( stderr, "[FALHA COMUNICACAO COM CENTRAL] CENTRAL nao recebeu a notificacao de entrega pelo ESTAFETA" );
                }
                else {
                    fprintf( stdout, "[SUCESSO] A CENTRAL foi informada do pedido de informacao sobre ganhos" );
                }
                continue;
            }

            // Comando aceita pedido -----------------------------------------------------------------------------------
            if ( res == 2 && strcmp( comando, "aceita" ) == 0 ) {
                //Ocupado nao pode aceitar pedidos
                if ( ocupado ) {
                    fprintf( stderr, "[FALHA DE COMANDO] ESTAFETA tem pedido em curso" );
                    continue;
                }

                if ( fd_estafeta2central == -1 ) {
                    fprintf( stderr, "[FALHA NO PROGRAMA] Erro na abertura para escrita do Named Pipe ESTAFETA->CENTRAL" );
                    continue;
                }

                MsgEstafAceitaPedido msg_aceita_pedido;
                strcpy( msg_aceita_pedido.tipo, TMSG_EST_ACEITA );
                strcpy( msg_aceita_pedido.username, nome );
                msg_aceita_pedido.id_pedido = args_id_pedido;

                if ( write( fd_estafeta2central, &msg_aceita_pedido, sizeof(msg_aceita_pedido) ) == -1 ) {
                    fprintf( stderr, "[FALHA COMUNICACAO COM CENTRAL] CENTRAL nao recebeu a aceitacao de pedido pelo ESTAFETA" );
                }
                else {
                    fprintf( stdout, "[SUCESSO] ESTAFETA informou a CENTRAL que aceita pedido %d", args_id_pedido );
                }
                continue;
            }

            if ( res > 2 ) {
                fprintf( stderr, "[FALHA NO INPUT] Erro na leitura de comando" );
                continue;
            }
        }


        // LE DO PIPE CENTRAL->ESTAFETA
        if ( FD_ISSET( fd_central2estafeta, &fdset ) ) {


            char tipo_msg[TAM_TIPO];

            // leitura do tipo de mensagem que esta no pipe
            int res = recebeBytes( fd_central2estafeta, tipo_msg, TAM_TIPO );

            if (res > 0) {
                if ( res == 1 ) {
                    fprintf( stderr, "[FALHA LEITURA DE MSG] O processo da CENTRAL parece ter terminado. A sair..." );
                }else if ( res == 2 ) {
                    fprintf( stderr, "[FALHA LEITURA DE MSG] Erro na leitura do tipo de mensagem proveniente da CENTRAL" );
                }
                encerra = 1;
                break;
            }

            if ( strncmp( tipo_msg, TMSG_PEDIDO, TAM_TIPO) == 0 ) {

                MsgPedido msg_struct;
                int tam_em_falta = sizeof(msg_struct) - TAM_TIPO;
                char resto_mensagem[tam_em_falta];
                char msg_completa_char[sizeof(MsgPedido)];

                // leitura do resto da mensagem que esta no pipe
                int res = recebeBytes( fd_central2estafeta, resto_mensagem, tam_em_falta );
                if (res > 0) {
                    if ( res == 1 ) {
                        fprintf( stderr, "[FALHA LEITURA DE MSG] O processo da CENTRAL parece ter terminado. A sair..." );
                    }else if ( res == 2 ) {
                        fprintf( stderr, "[FALHA LEITURA DE MSG] Erro na leitura do corpo da mensagem proveniente da CENTRAL" );
                    }
                    encerra = 1;
                    break;
                }
                memcpy(&msg_completa_char, tipo_msg, TAM_TIPO);
                memcpy(msg_completa_char + TAM_TIPO, resto_mensagem, tam_em_falta);
                memcpy(&msg_struct, msg_completa_char, sizeof(MsgPedido));

            }else if ( strncmp( tipo_msg, TMSG_CEN_TERM, TAM_TIPO ) == 0 ) {

            }
            if ( strncmp( tipo_msg, TMSG_EST_ACEITA , TAM_TIPO) == 0 ) {}
            if ( strncmp( tipo_msg, TMSG_CEN_REG , TAM_TIPO) == 0 ) {}
            if ( strncmp( tipo_msg, TMSG_CEN_ESTADO , TAM_TIPO) == 0 ) {}
            if ( strncmp( tipo_msg, TMSG_CEN_GANHOS , TAM_TIPO) == 0 ) {}
        }
    }

    close( fd_central2estafeta );
    close( fd_estafeta2central );
    unlink( nome_pipe_rececao );
    unlink( nome_pipe_envio );

    return 0;
}
