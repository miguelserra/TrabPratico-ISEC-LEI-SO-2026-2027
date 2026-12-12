//
// Created by miguel on 08/12/2026.
//

#include "central_manutencao.h"

#include <stdio.h>

#include "../estruturas.h"
#include <unistd.h>
#include <sys/wait.h>

void* manutencaoCentral( void* pvoid_dados ) {
    DadosCentral* pdados = pvoid_dados;

    while ( 1 ) {
        // VERIFICA SE CENTRAL VAI ENCERRAR
        pthread_mutex_lock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$
        if ( pdados->encerra ) {
            pthread_mutex_unlock( pdados->mutex ); //$$$$$$$$$$$$
            break;
        }
        int max_estafetas = pdados->max_estafetas;
        pthread_mutex_unlock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$

        // LIMPA PEDIDOS EXPIRADOS
        for ( int i = 0; i < TAM_ARRAY_PEDIDOS; ++i ) {
            pthread_mutex_lock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$
            if ( pdados->pedidos[i].estado == PDD_POR_ATRIBUIR && pdados->pedidos[i].t_expiracao < time( NULL ) ) {
                pdados->pedidos[i].estado = PDD_EXPIRADO;
                pdados->info_pedidos.expirados++;
                pdados->info_pedidos.por_atribuir--;
                printf( "[MANUTENCAO] Pedido %d expirado\n", pdados->pedidos[i].id );
            }
            pthread_mutex_unlock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$
        }

        // JOIND THREADS DE ESTAFETAS QUE SAIRAM
        for ( int i = 0; i < max_estafetas; ++i ) {
            pthread_mutex_lock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$

            if ( pdados->estafetas[i].estado == EST_SAIU ) {
                pthread_mutex_unlock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$

                if ( pthread_join( pdados->th_estafetas[i], NULL ) == 0 ) {
                    pthread_mutex_lock( pdados->mutex );//$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$
                    unlink( pdados->estafetas[i].pipe_le );
                    unlink( pdados->estafetas[i].pipe_escreve );
                    pdados->estafetas[i].estado = EST_LUGAR_VAGO;
                    pthread_mutex_unlock( pdados->mutex );//$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$
                }
            }
            else {
                pthread_mutex_unlock( pdados->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$
            }
        }

        sleep( 1 );
    }

    pthread_exit( NULL );
}
