//
// Created by miguel on 08/12/2026.
//

#include <errno.h>
#include "commonfuncs.h"
#include <unistd.h>

int recebeDeFileDescriptor(int fd, char* msg_recebida, int TAM_ESPERADO) {

    int total = 0;

    while (total < TAM_ESPERADO) {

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
