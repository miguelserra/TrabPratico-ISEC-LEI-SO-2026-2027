//
// Created by miguel on 08/12/2026.
//

#include "central_manutencao.h"
#include <unistd.h>

void* manutencaoCentral( void* param ) {
    DadosCentral* pdados = param;

    while ( 1 ) {
        // VERIFICA SE CENTRAL VAI ENCERRAR

        // VERIFICA EXPIRACAO DOS PEDIDOS

        // RECOLHE THREADS DE ESTAFETAS QUE SAIRAM

        sleep( 1 );
    }

    pthread_exit( NULL );
}
