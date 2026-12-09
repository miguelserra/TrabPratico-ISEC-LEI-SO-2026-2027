//
// Created by miguel on 08/12/2026.
//

#include <errno.h>
#include <unistd.h>

#include "commonfuncs.h"

#include <stdio.h>
#include <string.h>

#include "estruturas.h"

/*
#define CONCLUIDO 0
#define EXPIRADO 1
#define PERDIDO 2
#define POR_ATRIBUIR 3
#define EM_CURSO 4
*/
const char* arr_estados_pedido[] = {"concluido", "expirado", "perdido", "por atribuir", "em curso"};


int recebeBytes( int fd, char* msg_recebida, int TAM_ESPERADO ) {
    int total = 0;

    while ( total < TAM_ESPERADO ) {
        int nbytes = read( fd, msg_recebida + total, TAM_ESPERADO - total );

        if ( nbytes == 0 ) {
            return 1;
        }

        if ( nbytes < 0 ) {
            if ( errno == EINTR ) {
                continue; //se interrompeu por receber sinal
            }
            return 2;
        }

        total += nbytes;
    }

    return 0;
}


void reconstroiMsg( char* tipo_msg, char* corpo_msg, void* msg_completa, int TAM_MSG ) {
    int tam_em_falta = TAM_MSG - TAM_TIPO;
    char msg_completa_char[TAM_MSG];

    memcpy( msg_completa_char, tipo_msg, TAM_TIPO );
    memcpy( msg_completa_char + TAM_TIPO, corpo_msg, tam_em_falta );
    memcpy( msg_completa, msg_completa_char, TAM_MSG );
}

int recebeCorpoMsg(int fd, char* tipo_msg, void* msg, int TAM_MSG) {

    int tam_em_falta = TAM_MSG - TAM_TIPO;

    if (tam_em_falta == 0) {
        reconstroiMsg(tipo_msg, NULL, msg, TAM_MSG);
        return 0;
    }

    char resto_mensagem[tam_em_falta];

    int res = recebeBytes(fd, resto_mensagem, tam_em_falta);

    if (res == 0)
        reconstroiMsg(tipo_msg, resto_mensagem, msg, TAM_MSG);

    return res;
}

void avisaFalhaPipeEstafeta( int res ) {
    switch ( res ) {
        case 1:
            fprintf( stderr, "[FALHA LEITURA DE MSG] O processo da CENTRAL parece ter terminado. A sair..." );
            break;
        case 2:
            fprintf( stderr, "[FALHA LEITURA DE MSG] Erro na leitura do corpo da mensagem proveniente da CENTRAL" );
            break;
    }
}
