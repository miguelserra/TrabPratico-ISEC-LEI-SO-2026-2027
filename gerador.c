//
// Created by miguel on 12/12/2026.
//

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "estruturas.h"


char restaurantes[][TAM_NOME_LUGAR] = {
    "mc_ronaldos",
    "marisqueira_estugarda",
    "ze_manel_das_tibias",
    "cervejaria_pratica"
};

char clientes[][TAM_NOME_LUGAR] = {
    "r_lutchadores",
    "capela_s_rose",
    "humberto_gross",
    "av_meses_silva"
};


volatile sig_atomic_t encerra = 0;

void sair( int s, siginfo_t* i, void* v ) {
    (void)s;
    (void)i;
    (void)v;
    encerra = 1;
}

int gera_id( int id_gerador ) {
    static int n = 0;
    return id_gerador * 1000 + (++n);
}


//$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$

int main( int argc, char** argv ) {
    setbuf( stdout, NULL );
    time_t ts_prox_pedido;


    if ( argc != 2 ) {
        fprintf( stderr, "[FALHA GERADOR PEDIDOS] Argumentos invalidos: uso 'gerador <n>, onde n > 0'\n" );
        return EXIT_FAILURE;
    }

    int id_gerador = atoi( argv[1] );

    if ( id_gerador < 1 ) {
        fprintf( stderr, "[FALHA GERADOR PEDIDOS] Argumentos invalidos: uso 'gerador <n>, onde n > 0'\n" );
        return EXIT_FAILURE;
    }

    // ######################################################################################################################
    // VARIAVEIS DE AMBIENTE ###############################################################################################

    int intmin = INTMIN;
    int intmax = INTMAX;

    char* va_intmin = getenv( "INTMIN" );
    char* va_intmax = getenv( "INTMAX" );

    if ( va_intmin != NULL ) { intmin = atoi( va_intmin ); }
    if ( va_intmax != NULL ) { intmax = atoi( va_intmax ); }

    if ( intmin < 1 || intmax < intmin ) {
        fprintf( stderr, "[FALHA GERADOR PEDIDOS] Valores invalidos de INTMIN ou INTMAX\n" );
        return EXIT_FAILURE;
    }

    char* nome_pipe_central = getenv( "CENTRAL_PIPE" );

    if ( nome_pipe_central == NULL || strlen( nome_pipe_central ) == 0 ) {
        fprintf( stderr, "[FALHA GERADOR PEDIDOS] Variavel de ambiente CENTRAL_PIPE nao definida\n" );
        return EXIT_FAILURE;
    }

    // ######################################################################################################################
    // GESTAO DE SINAIS #####################################################################################################

    struct sigaction sa = {0};
    sa.sa_sigaction = sair;
    sa.sa_flags = SA_SIGINFO;
    sigemptyset( &sa.sa_mask );
    sigaction( SIGTERM, &sa, NULL );


    // IGNORA SIGPIPE
    struct sigaction sa_pipe = {0};
    sa_pipe.sa_handler = SIG_IGN;
    sigemptyset( &sa_pipe.sa_mask );
    sigaction( SIGPIPE, &sa_pipe, NULL );

    // ######################################################################################################################
    // ABRE CENTRAL_PIPE ####################################################################################################

    int fd_central = open( nome_pipe_central, O_WRONLY | O_NONBLOCK );

    if ( fd_central == -1 ) {
        perror( "[FALHA GERADOR PEDIDOS] Erro na abertura do CENTRAL_PIPE" );
        return EXIT_FAILURE;
    }


    // ######################################################################################################################
    // FORK #################################################################################################################
    pid_t pid = fork();

    if ( pid < 0 ) {
        perror( "[FALHA GERADOR PEDIDOS] Erro na criacao de FORK para GERADOR." );
        return EXIT_FAILURE;
    }

    if ( pid == 0 ) {
        //******************************************************************************************************************
        //*** GERADOR ***

        srand( time( NULL ) );

        while ( !encerra ) {
            int id_pedido = gera_id( id_gerador );

            MsgPedido msg = {0};
            strcpy( msg.tipo, TMSG_PEDIDO );

            int idxO = rand() % 4;
            int idxD = rand() % 4;
            float peso = (rand() % 400 + 100) * 0.01;

            sprintf( msg.corpo, "%d %s %s %.2f", id_pedido, restaurantes[idxO], clientes[idxD], peso );

            //Envia MSG
            int nbytes = write( fd_central, &msg, sizeof(msg) );

            if ( nbytes != sizeof(msg) ) {
                fprintf( stderr, "[FALHA GERADOR PEDIDOS] Falha na comunicacao com a CENTRAL. A terminar...\n" );
                break;
            }

            sleep( intmin + rand() % (intmax - intmin + 1) );
        }
        // ENCERRAMENTO GERADOR

        close( fd_central );
        return EXIT_SUCCESS;
    }

    //******************************************************************************************************************
    //*** PAI ***

    close( fd_central );
    printf( "[GERADOR] Iniciado gerador %d com PID %d\n", id_gerador, pid );

    return EXIT_SUCCESS;
}