//
// Created by miguel on 09/12/2026.
//

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/stat.h>

#include "central_pipe.h"


int iniciaCentralPipe( DadosCentral* dados_glob ) {

    //VERIFICA EXISTENCIA DE NAMED PIPE CENTRAL_PIPE -> INDICIA UMA CENTRAL EM FUNCIONAMENTO
    if ( access( CENTRAL_PIPE, F_OK ) == 0 ) {
        fprintf( stderr, "[FALHA NO PROGRAMA] Uma CENTRAL ja se encontra em execucao. A terminar...\n" );
        exit( EXIT_FAILURE );
    }

    if ( mkfifo( CENTRAL_PIPE, 0666 ) == -1 ) {
        if ( errno == EEXIST ) {
            fprintf( stderr, "[FALHA NO PROGRAMA] Uma CENTRAL ja se encontra em execucao. A terminar...\n" );
        }
        else {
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
}

void encerraCentralPipe( DadosCentral* dados_glob ) {
    close( dados_glob->fd_central_pipe );
    unlink( CENTRAL_PIPE );
}