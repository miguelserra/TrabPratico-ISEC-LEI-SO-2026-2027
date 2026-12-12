#include <errno.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <string.h>
#include <fcntl.h>
#include <time.h>
#include <sys/types.h>
#include <sys/stat.h>

#include "estruturas.h"
#include "commonfuncs.h"

int encerra = 0;

void printEntregaEmCurso( MsgInfoEstado* pmsg );
void printAnuncioPedido( MsgAnuncioPedido* pmsg );
void printGanhosEstafeta( MsgInfoGanhos* pmsg );
void avisaFalhaCentralPipe( int res );

int main( int argc, char** argv ) {
    // IMPRIME DE IMEDIATTO NA CONSOLA #################################################################################
    setbuf( stdout, NULL );

    // VARIAVEIS #######################################################################################################
    int pid = getpid();
    int nbytes;
    char nome[TAM_USERNAME];

    int fd_reg_central_envio;
    int fd_estafeta2central;
    int fd_central2estafeta;


    // LE VARIAVEL DE AMBIENTE CENTRAL_PIPE
    char* nome_pipe_central = getenv( "CENTRAL_PIPE" );

    if ( nome_pipe_central == NULL || strlen( nome_pipe_central ) == 0 ) {
        fprintf( stderr, "[FALHA NO PROGRAMA] Variavel CENTRAL_PIPE nao definida\n" );
        return EXIT_FAILURE;
    }

    // VERIFICA SE CENTRAL ESTA ONLINE (SE CENTRAL_PIPE EXISTE -> CENTRAL A CORRER)
    if ( access( nome_pipe_central, F_OK ) != 0 ) {
        perror( "[FALHA COMUNICACAO COM CENTRAL] A CENTRAL nao esta' em execucao. Inicie o processo da CENTRAL e tente de novo\n" );
        exit( 0 );
    }

    // LE ARGUMENTOS ###################################################################################################
    if ( argc != 2 ) {
        perror( "[FALHA NO PROGRAMA] Numero de argumentos passados e' invalido. Uso: './estafeta <nome_do_estafeta>'\n" );
        exit( EXIT_FAILURE );
    }
    if ( strlen( argv[1] ) > TAM_USERNAME ) {
        fprintf( stderr, "[FALHA NO PROGRAMA] Username introduzido é muito longo (max %d char)\n", TAM_USERNAME );
        exit( EXIT_FAILURE );
    }
    strcpy( nome, argv[1] );


    // CRIA NAMED PIPE EXCLUSIVO SEND:CENTRAL-->RCV:ESTAFETA ####################################################
    char nome_pipe_rececao[TAM_MAX_STR];
    sprintf( nome_pipe_rececao, ESTAF_PIPE_INP_TEMPL, pid );
    if ( mkfifo( nome_pipe_rececao, 0666 ) == -1 ) {
        perror( "[FALHA NO PROGRAMA] Erro na criacao do Named Pipe CENTRAL-->ESTAFETA\n" );
        exit( EXIT_FAILURE );
    }


    // CRIA NAMED PIPE EXCLUSIVO SEND:ESTAFETA-->RCV:CENTRAL ####################################################
    char nome_pipe_envio[TAM_MAX_STR];
    sprintf( nome_pipe_envio, ESTAF_PIPE_OUT_TEMPL, pid );
    if ( mkfifo( nome_pipe_envio, 0666 ) == -1 ) {
        perror( "[FALHA NO PROGRAMA] Erro na criacao do Named Pipe ESTAFETA-->CENTRAL\n" );
        unlink( nome_pipe_rececao );
        exit( EXIT_FAILURE );
    }

    // ABRE O NAMED PIPE CENTRAL_PIPE PARA FAZER REGISTO DO ESTAFETA NA CENTRAL ########################################
    fd_reg_central_envio = open( nome_pipe_central, O_WRONLY | O_NONBLOCK );
    if ( fd_reg_central_envio == -1 ) {
        perror( "[FALHA NO PROGRAMA] Erro na abertura do Named Pipe CENTRAL_PIPE para escrita\n" );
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

    nbytes = (int)write( fd_reg_central_envio, &msg_registo, sizeof( MsgEstafRegisto ) );

    if ( nbytes != sizeof( MsgEstafRegisto ) ) {
        fprintf( stderr, "[FALHA COMUNICACAO COM CENTRAL] CENTRAL nao recebeu o registo\n" );
        encerra = 1;
    }
    //se teve sucesso, missao cumprida e termina a comunicacao via este pipe
    close( fd_reg_central_envio );

    // ABRE O NAMED PIPE CENTRAL->ESTAFETA #############################################################################
    fd_central2estafeta = open( nome_pipe_rececao, O_RDONLY );
    if ( fd_central2estafeta == -1 ) {
        perror( "[FALHA NO PROGRAMA] Erro na abertura do Named Pipe CENTRAL-->ESTAFETA para leitura\n" );
        unlink( nome_pipe_rececao );
        unlink( nome_pipe_envio );
        exit( EXIT_FAILURE );
    }

    // AGUARDA RESPOSTA DE ACEITACAO DO REGISTO DO ESTAFETA NA CENTRAL (BLOQUEANTE??) ##################################
    MsgConfirmaRegisto msg_aceitacao_registo;
    nbytes = read( fd_central2estafeta, &msg_aceitacao_registo, sizeof( MsgConfirmaRegisto ) );
    if ( nbytes != sizeof( MsgConfirmaRegisto ) ) {
        fprintf( stderr, "[FALHA COMUNICACAO COM CENTRAL] Falha na rececao da aceitacao de registo de ESTAFETA pela CENTRAL\n" );
        encerra = 1; //salta while e encerra
    }
    else {
        switch ( msg_aceitacao_registo.aceite ) {
            case REG_ACEITE:
                fprintf( stdout, "[SUCESSO] ESTAFETA registado com o USERNAME=%s e ID=%d pela CENTRAL\n", nome, pid );
                break;
            case REG_SEM_VAGAS:
                fprintf( stderr, "[FALHOU REGISTO NA CENTRAL] Sem vagas para novos ESTAFETAS\n" );
                encerra = 1;
                break;
            case REG_USERNAME_DUP:
                fprintf( stderr, "[FALHOU REGISTO NA CENTRAL] USERNAME escolhido para ESTAFETA ja existe\n" );
                encerra = 1;
                break;
            default:
                fprintf( stderr, "[FALHOU REGISTO NA CENTRAL] Erro na comunicacao com ESTAFETA\n" );
                encerra = 1;
                break;
        }
    }

    if ( encerra ) {
        close( fd_central2estafeta );
        unlink( nome_pipe_rececao );
        unlink( nome_pipe_envio );
        exit( EXIT_FAILURE );
    }


    // #################################################################################################################
    // SE O REGISTO TEVE SUCESSO, ESTAFETA INICIA INTERFACE DE COMANDOS + COMUNICAÇAO BI-DIRECCIONAL COM A CENTRAL #####


    // ABRE O NAMED PIPE ESTAFETA->CENTRAL #############################################################################
    fd_estafeta2central = open( nome_pipe_envio, O_WRONLY );
    if ( fd_estafeta2central == -1 ) {
        perror( "[FALHA NO PROGRAMA] Erro na abertura do Named Pipe CENTRAL-->ESTAFETA para escrita\n" );
        unlink( nome_pipe_rececao );
        unlink( nome_pipe_envio );
        exit( EXIT_FAILURE );
    }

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
            fprintf( stderr, "[FALHA NO PROGRAMA] Erro no select\n" );
            break; //                                                                                       ««« SAI WHILE
        }

        // ################################################################################################################
        // LE DO TECLADO
        if ( FD_ISSET( STDIN_FILENO, &fdset ) ) {
            comando[0] = '\0';
            int args_id_pedido; //unico argumento

            //input da consola
            char buffer[TAM_MAX_STR];
            buffer[0] = '\0';
            nbytes = read( STDIN_FILENO, buffer, TAM_MAX_STR - 1 );
            if ( nbytes == 0 ) { break; }
            if ( nbytes < 0 ) {
                fprintf( stderr, "[FALHA NO INPUT] Erro na leitura de comando\n" );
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
                    fprintf( stderr, "[FALHA COMUNICACAO COM CENTRAL] CENTRAL nao recebeu a notificacao de saida pelo ESTAFETA\n" );
                }
                else {
                    fprintf( stdout, "[SUCESSO] A CENTRAL foi informada da saida do ESTAFETA\n" );
                }
                break; //                                                                                   ««« SAI WHILE
            }

            // Comando "entrege" -------------------------------------------------------------------------------------------
            if ( res == 1 && strcmp( comando, "entregue" ) == 0 ) {
                MsgEstafEntregaConcluida msg_conclui_pedido;
                strcpy( msg_conclui_pedido.tipo, TMSG_EST_CONCLUI );
                strcpy( msg_conclui_pedido.username, nome );

                if ( write( fd_estafeta2central, &msg_conclui_pedido, sizeof(msg_conclui_pedido) ) == -1 ) {
                    fprintf( stderr, "[FALHA COMUNICACAO COM CENTRAL] CENTRAL nao recebeu a notificacao de entrega pelo ESTAFETA\n" );
                }
                else {
                    fprintf( stdout, "[SUCESSO] A CENTRAL foi notificada da entrega do pedido em curso\n" );
                }
                continue;
            }


            // Comando "estado" -------------------------------------------------------------------------------------------
            if ( res == 1 && strcmp( comando, "estado" ) == 0 ) {
                MsgEstafPedeEstado msg_estado;
                strcpy( msg_estado.tipo, TMSG_EST_ESTADO );
                strcpy( msg_estado.username, nome );

                if ( write( fd_estafeta2central, &msg_estado, sizeof(msg_estado) ) == -1 ) {
                    fprintf( stderr, "[FALHA COMUNICACAO COM CENTRAL] CENTRAL nao recebeu o pedido de INFO ESTADO pelo ESTAFETA\n" );
                }
                else {
                    fprintf( stdout, "[SUCESSO] A CENTRAL foi informada do pedido de INFO ESTADO\n" );
                }
                continue;
            }

            // Comando "ganhos" -------------------------------------------------------------------------------------------
            if ( res == 1 && strcmp( comando, "ganhos" ) == 0 ) {
                MsgEstafInfoGanhos msg_ganhos;
                strcpy( msg_ganhos.tipo, TMSG_EST_GANHOS );
                strcpy( msg_ganhos.username, nome );

                if ( write( fd_estafeta2central, &msg_ganhos, sizeof(msg_ganhos) ) == -1 ) {
                    fprintf( stderr, "[FALHA COMUNICACAO COM CENTRAL] CENTRAL nao recebeu o pedido de INFO GANHOS pelo ESTAFETA\n" );
                }
                else {
                    fprintf( stdout, "[SUCESSO] A CENTRAL foi informada do pedido de INFO GANHOS\n" );
                }
                continue;
            }

            // Comando aceita pedido -----------------------------------------------------------------------------------
            if ( res == 2 && strcmp( comando, "aceita" ) == 0 ) {
                //Ocupado nao pode aceitar pedidos
                if ( fd_estafeta2central == -1 ) {
                    fprintf( stderr, "[FALHA NO PROGRAMA] Erro na abertura para escrita do Named Pipe ESTAFETA->CENTRAL\n" );
                    continue;
                }

                MsgEstafAceitaPedido msg_aceita_pedido;
                strcpy( msg_aceita_pedido.tipo, TMSG_EST_ACEITA );
                strcpy( msg_aceita_pedido.username, nome );
                msg_aceita_pedido.id_pedido = args_id_pedido;

                if ( write( fd_estafeta2central, &msg_aceita_pedido, sizeof(msg_aceita_pedido) ) == -1 ) {
                    fprintf( stderr, "[FALHA COMUNICACAO COM CENTRAL] CENTRAL nao recebeu a aceitacao de pedido pelo ESTAFETA\n" );
                }
                else {
                    fprintf( stdout, "[SUCESSO] ESTAFETA informou a CENTRAL que aceita pedido %d\n", args_id_pedido );
                }

                continue;
            }
            else {
                fprintf( stderr, "[FALHA NO INPUT] Erro na leitura de comando\n" );
                continue;
            }
        }

        // ################################################################################################################
        // LE DO PIPE CENTRAL->ESTAFETA
        if ( FD_ISSET( fd_central2estafeta, &fdset ) ) {
            //
            // leitura do tipo de mensagem que esta no pipe
            char tipo_msg[TAM_TIPO];
            encerra = recebeBytes( fd_central2estafeta, tipo_msg, TAM_TIPO );
            avisaFalhaCentralPipe( encerra );
            if ( encerra ) { break; }

            //--------------------------------------------------------------------------------------------------------

            if ( strncmp( tipo_msg, TMSG_ANUNCIO, TAM_TIPO ) == 0 ) {
                //anuncio de pedido
                MsgAnuncioPedido msg;
                encerra = recebeCorpoMsg( fd_central2estafeta, tipo_msg, &msg, sizeof(msg) );
                avisaFalhaCentralPipe( encerra );
                if ( encerra ) { break; }

                printAnuncioPedido( &msg );
            }
            else if ( strncmp( tipo_msg, TMSG_CEN_ATRIBUI, TAM_TIPO ) == 0 ) {
                //central dá feedback se estafeta fica com pedido
                MsgAtribuiPedido msg;
                encerra = recebeCorpoMsg( fd_central2estafeta, tipo_msg, &msg, sizeof(msg) );
                avisaFalhaCentralPipe( encerra );
                if ( encerra ) { break; }

                if ( msg.estado_pedido < 0 ) {
                    printf( "[CENTRAL-ERRO] Pedido com ID: %d nao existe\n", msg.id_pedido );
                }
                else if ( msg.estado_pedido == PDD_EM_CURSO ) {
                    printf( "[CENTRAL] %s atribuido o Pedido %d\n", msg.atribuido ? "Foi-lhe" : "Nao lhe foi", msg.id_pedido );
                }
                else {
                    printf( "[CENTRAL] O Pedido %d esta %s\n", msg.id_pedido, arr_estados_pedido[msg.estado_pedido] );
                }
            }
            else if ( strncmp( tipo_msg, TMSG_CEN_ESTADO, TAM_TIPO ) == 0 ) {
                MsgInfoEstado msg;
                encerra = recebeCorpoMsg( fd_central2estafeta, tipo_msg, &msg, sizeof(msg) );
                avisaFalhaCentralPipe( encerra );
                if ( encerra ) { break; }

                if ( msg.ocupado ) {
                    printf( "[CENTRAL] (-) ESTAFETA OCUPADO (-)\n" );
                    printEntregaEmCurso( &msg );
                }
                else {
                    printf( "[CENTRAL] (/) ESTAFETA LIVRE (/)\n" );
                }
            }
            else if ( strncmp( tipo_msg, TMSG_CEN_GANHOS, TAM_TIPO ) == 0 ) {
                MsgInfoGanhos msg;
                encerra = recebeCorpoMsg( fd_central2estafeta, tipo_msg, &msg, sizeof(msg) );
                avisaFalhaCentralPipe( encerra );
                if ( encerra ) { break; }

                printGanhosEstafeta( &msg );
            }
            else if ( strncmp( tipo_msg, TMSG_CEN_TERM, TAM_TIPO ) == 0 ) {
                //central vai fechar por hoje
                MsgTerminaEst msg;
                encerra = recebeCorpoMsg( fd_central2estafeta, tipo_msg, &msg, sizeof(msg) );
                avisaFalhaCentralPipe( encerra );
                break; //TERMINA O ESTAFETA!
            }
        }
    }

    close( fd_central2estafeta );
    close( fd_estafeta2central );
    unlink( nome_pipe_rececao );
    unlink( nome_pipe_envio );

    return 0;
}

void printAnuncioPedido( MsgAnuncioPedido* pmsg ) {
    //https://www.w3schools.com/c/c_date_time.php
    time_t t_expira = pmsg->pedido.t_expiracao;
    struct tm* t = localtime( &t_expira );

    printf( "\n[CENTRAL] *** NOVO ANUNCIO ***\n" );
    printf( "\tPedido ID: %d\n", pmsg->pedido.id );
    printf( "\tOrigem: %s\n", pmsg->pedido.origem );
    printf( "\tDestino: %s\n", pmsg->pedido.destino );
    printf( "\tPeso: %.2f kg\n", pmsg->pedido.peso );
    printf( "\tVALOR: %.2f euros\n", pmsg->pedido.tarifa );
    printf( "\tEXPIRA AS %02d:%02d:%02d\n", t->tm_hour, t->tm_min, t->tm_sec );
};

void printEntregaEmCurso( MsgInfoEstado* pmsg ) {
    printf( "\tPedido ID: %d\n", pmsg->pedido.id );
    printf( "\tOrigem: %s\n", pmsg->pedido.origem );
    printf( "\tDestino: %s\n", pmsg->pedido.destino );
    printf( "\tPeso: %.2f kg\n", pmsg->pedido.peso );
    printf( "\tVALOR: %.2f euros\n", pmsg->pedido.tarifa );
}

void printGanhosEstafeta( MsgInfoGanhos* pmsg ) {
    printf( "\n[CENTRAL] $ STATS DO ESTAFETA $\n" );
    printf( "\tTotal de entregas concluidas:\t%d\n", pmsg->entregas_concluidas );
    printf( "\tSaldo acumulado de ganhos:\t%.2f\n", pmsg->ganhos_acumulados );
}

void avisaFalhaCentralPipe( int res ) {
    switch ( res ) {
        case 1:
            fprintf( stderr, "[FALHA LEITURA DE MSG] O processo da CENTRAL parece ter terminado. A sair..." );
            break;
        case 2:
            fprintf( stderr, "[FALHA LEITURA DE MSG] Erro na leitura do corpo da mensagem proveniente da CENTRAL" );
            break;
    }
}
