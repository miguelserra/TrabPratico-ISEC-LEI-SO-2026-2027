//
// Created by miguel on 08/12/2026.
//

#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <errno.h>

#include "central_tarifador.h"

int calculaTarifa( DadosCentral* pdados, char* args, float* pdistancia, float* ptarifa, int debug_mode ) {
    //
    int nbytes;
    char buffer[TAM_MAX_STR];
    char retstr[TAM_MAX_STR];

    // ENVIA PEDIDO PARA TARIFADOR
    int len_args = strlen( args );
    args[len_args] = '\n';
    args[len_args + 1] = '\0';

    pthread_mutex_lock( pdados->mutex );
    nbytes = write( pdados->fd_envio_tarifador, args, len_args + 1 );
    pthread_mutex_unlock( pdados->mutex );

    if ( nbytes < 0 ) {
        fprintf( stderr, "[FALHA TARIFADOR] Erro no escrever para o tarifador.\n" );
        return EXIT_FAILURE;
    }

    // LE REPOSTA DO TARIFADOR
    buffer[0] = '\0';
    while ( 1 ) {
        pthread_mutex_lock( pdados->mutex );
        nbytes = read( pdados->fd_rececao_tarifador, retstr, sizeof(retstr) - 1 );
        pthread_mutex_unlock( pdados->mutex );

        if ( nbytes < 1 ) {
            fprintf( stderr, "[FALHA TARIFADOR] Erro a ler do tarifador.\n" );
            break;
        }

        retstr[nbytes] = '\0';
        strncat( buffer, retstr, nbytes );

        if ( retstr[nbytes - 1] == '\n' ) {
            if ( debug_mode ) { fprintf( stdout, "* tarifador respondeu: %s", buffer ); }
            break;
        }
    }

    if ( sscanf( buffer, "%f %f", pdistancia, ptarifa ) != 2 || strcmp( buffer, "0.0 0.00\n" ) == 0 ) {
        fprintf( stderr, "[FALHA TARIFADOR] PEDIDO ANULADO: Erro no calculo da tarifa.\n" );
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}

//############################################################################################################3
//############################################################################################################3
//############################################################################################################3
//############################################################################################################3
//############################################################################################################3


int iniciaTarifador( DadosCentral* pdados ) {
    // ######################################################################################################################
    // CAMINHO PARA TARIFADOR ###############################################################################################
    char path_tarifador[256];

    if ( getenv( "BINDIR" ) != NULL && strlen( getenv( "BINDIR" ) ) < 255 ) {
        strcpy( path_tarifador, getenv( "BINDIR" ) );
    }
    else {
        strcpy( path_tarifador, BINDIR );
        fprintf( stderr, "[AVISO TARIFADOR] Falha na leitura de variavel de ambiente BINDIR. Atribuido valor por omissao -> \"./\"\n" );
    }

    if ( path_tarifador[strlen( path_tarifador ) - 1] == '/' ) {
        path_tarifador[strlen( path_tarifador ) - 1] = '\0';
    }

    if ( strlen( path_tarifador ) + 1 + strlen( TARIFADOR ) > 255 ) {
        fprintf( stderr, "[FALHA TARIFADOR] Erro no caminho do TARIFADOR. Nome do caminho é muito comprido.\n" );
        return EXIT_FAILURE;
    }

    strcat( strcat( path_tarifador, "/" ), TARIFADOR );


    // ######################################################################################################################
    // PIPES ANONIMOS ######################################################################################################

    int fd_central[2];
    int fd_tarifador[2];

    if ( pipe( fd_central ) == -1 ) {
        perror( "[FALHA TARIFADOR] Erro na criacao do Pipe Anonimo CENTRAL-->TARIFADOR." );
        return EXIT_FAILURE;
    }

    if ( pipe( fd_tarifador ) == -1 ) {
        perror( "[FALHA TARIFADOR] Erro na criacao do Pipe Anonimo TARIFADOR-->CENTRAL" );
        close( fd_central[0] );
        close( fd_central[1] );
        return EXIT_FAILURE;
    }


    // ######################################################################################################################
    // FORK #################################################################################################################

    pid_t pid = fork();

    if ( pid < 0 ) {
        perror( "[FALHA TARIFADOR] Erro na criacao de FORK para TARIFADOR." );

        close( fd_central[0] );
        close( fd_central[1] );
        close( fd_tarifador[0] );
        close( fd_tarifador[1] );

        return EXIT_FAILURE;
    }

    if ( pid == 0 ) {
        //**************************************************************************************************************
        //*** TARIFADOR ************************************************************************************************

        close( fd_central[1] );
        close( fd_tarifador[0] );

        close( STDIN_FILENO );
        dup( fd_central[0] );
        close( fd_central[0] );

        close( STDOUT_FILENO );
        dup( fd_tarifador[1] );
        close( fd_tarifador[1] );

        execl( path_tarifador, TARIFADOR, NULL );

        perror( "[FALHA TARIFADOR] Erro na execucao do TARIFADOR" );
        _exit( EXIT_FAILURE );
    }

    //******************************************************************************************************************
    //*** CENTRAL ***

    close( fd_central[0] );
    close( fd_tarifador[1] );


    // ######################################################################################################################
    // GUARDA OS DADOS DO TARIFADOR #########################################################################################


    pdados->pid_tarifador = pid;
    pdados->fd_envio_tarifador = fd_central[1];
    pdados->fd_rececao_tarifador = fd_tarifador[0];


    return EXIT_SUCCESS;
}


void encerraTarifador( DadosCentral* dados_glob ) {
    close( dados_glob->fd_envio_tarifador );
    waitpid( dados_glob->pid_tarifador, NULL, 0 );
    close( dados_glob->fd_rececao_tarifador );
}
