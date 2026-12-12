#include <errno.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <string.h>
#include <sys/wait.h>


#include "central.h"
#include "central_atendimento.h"
#include "central_manutencao.h"
#include "central_tarifador.h"
#include "../estruturas.h"

volatile sig_atomic_t encerra = 0;

void sair( int s, siginfo_t* i, void* v ) {
    (void)s;
    (void)i;
    (void)v;
    encerra = 1;
    close( 0 );
}

void acorda( int s, siginfo_t* info, void* c ) {
    (void)s;
    (void)info;
    (void)c;
}

int main( int argc, char** argv ) {
    // DADOS ################################
    DadosCentral dados = {0};

    //##################################################################################################################
    // IMPRIME DE IMEDIATTO NA CONSOLA #################################################################################

    setbuf( stdout, NULL );

    //##################################################################################################################
    // GESTAO DE SINAIS

    struct sigaction sa = {0};
    sa.sa_sigaction = sair; //chama sair()
    sa.sa_flags = SA_SIGINFO;
    sigemptyset( &sa.sa_mask );
    sigaction( SIGINT, &sa, NULL );

    // acordar threeads
    struct sigaction act = {0};
    act.sa_sigaction = acorda;
    sigemptyset( &act.sa_mask );
    act.sa_flags = SA_SIGINFO;
    sigaction( SIGUSR1, &act, NULL );

    // ignorar SIGPIPE
    struct sigaction sa_pipe = {0};
    sa_pipe.sa_handler = SIG_IGN;
    sigemptyset( &sa_pipe.sa_mask );
    sigaction( SIGPIPE, &sa_pipe, NULL );


    //##################################################################################################################
    // LEITURA DE ARGUMENTOS / VARS AMBIENTE ###########################################################################
    configuracaoCentral( &dados, argc, argv );

    // ######################################################################################################################
    // TARIFADOR ###############################################################################################
    if ( iniciaTarifador( &dados ) == EXIT_FAILURE ) {
        return EXIT_FAILURE;
    }

    //##################################################################################################################
    // CENTRAL_PIPE
    if ( iniciaCentralPipe( &dados ) == EXIT_FAILURE ) {
        encerraTarifador( &dados );
        return EXIT_FAILURE;
    }


    //##################################################################################################################
    // INICIALIZACAO DO MUTEX GLOBAL ******************************************
    pthread_mutex_t mutex;
    pthread_mutex_init( &mutex, NULL );
    dados.mutex = &mutex;


    //##################################################################################################################
    // CRIACAO DAS THREADS *********************************************
    pthread_t th_atendimento_central;
    pthread_t th_manutencao;
    pthread_create( &th_atendimento_central, NULL, atendimentoCentral, &dados );
    pthread_create( &th_manutencao, NULL, manutencaoCentral, &dados );

    //##################################################################################################################
    // LEITURA DE COMANDOS ADMIN -> CENTRAL

    int nbytes;
    char comando[10];
    char buffer[TAM_MAX_STR];
    char args[TAM_MAX_STR];


    //##################################################################################################################
    // LOOP DE OPERACAO DA CENTRAL -------------------------------------------------------------------------------------
    //##################################################################################################################

    while ( !encerra ) {
        //LEITURA DA INSTRUCAO
        sleep( 1 );
        fprintf( stdout, "\nInstrucao: " );
        nbytes = read( STDIN_FILENO, buffer, TAM_MAX_STR - 2 );

        //VALIDA E REMOVE \n
        if ( nbytes < 1 ) continue;
        buffer[nbytes - 1] = '\0'; //limpa o \n

        //SEPARA COMANDO DOS ARGS
        comando[0] = '\0';
        args[0] = '\0';
        sscanf( buffer, "%9s %[^\n]", comando, args );

        //##################################################################################################################
        // CMD ENCERRA
        if ( strcmp( comando, "encerra" ) == 0 ) {
            if ( strlen( args ) > 0 ) {
                fprintf( stderr, "[FALHA COMANDO CENTRAL] Comando encerra nao recebe argumentos.\n" );
                continue;
            }
            encerra = 1;
            break;
        }
        //##################################################################################################################
        // CMD STATS
        else if ( strcmp( comando, "stats" ) == 0 ) {
            if ( strlen( args ) > 0 ) {
                fprintf( stderr, "[FALHA COMANDO CENTRAL] Comando stats nao recebe argumentos.\n" );
                continue;
            }
            mostraStats( &dados );
        }
        //##################################################################################################################
        // CMD PEDIDO (DEBUG)
        else if ( strcmp( comando, "pedido" ) == 0 ) {

            MsgPedido msg_pedido = {0};
            if ( strlen( args ) >= TAM_CORPO || strlen( args ) == 0 ) {
                fprintf( stderr, "[FALHA COMANDO CENTRAL] Uso: 'pedido <id> <origem> <destino> <peso>'\n" );
                continue;
            }

            strcpy( msg_pedido.tipo, TMSG_PEDIDO );
            strcpy( msg_pedido.corpo, args );

            if ( write( dados.fd_central_pipe, &msg_pedido, sizeof(msg_pedido) ) != sizeof(msg_pedido) ) {
                fprintf( stderr, "[FALHA COMANDO CENTRAL] Falha no envio do pedido\n" );
            }
        }
        //##################################################################################################################
        // CMD ESTAFETAS)
        else if ( strcmp( comando, "estafetas" ) == 0 ) {
            if ( strlen( args ) > 0 ) {
                fprintf( stderr, "[FALHA COMANDO CENTRAL] Comando 'estafetas' nao recebe argumentos.\n" );
                continue;
            }

            mostraEstafetas( &dados );
        }
        //##################################################################################################################
        // CMD PEDIDOS
        else if ( strcmp( comando, "pedidos" ) == 0 ) {
            if ( strlen( args ) > 0 ) {
                fprintf( stderr, "[FALHA COMANDO CENTRAL] Comando 'pedidos' nao recebe argumentos.\n" );
                continue;
            }

            mostraPedidos( &dados );
        }
        //##################################################################################################################
        // CMD MUDA PRAZO
        else if ( strcmp( comando, "prazo" ) == 0 ) {
            int novo_prazo;
            char caracter_a_mais;

            if ( sscanf( args, "%d %c", &novo_prazo, &caracter_a_mais ) != 1 ||
                novo_prazo <= 0 ) {
                fprintf( stderr, "[FALHA COMANDO CENTRAL] Argumentos invalidos. Uso: prazo <n>, onde n > 0\n" );
                continue;
            }

            pthread_mutex_lock( dados.mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$
            dados.prazo_aceitacao_pedido = novo_prazo;
            pthread_mutex_unlock( dados.mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$

            fprintf( stdout, "[CENTRAL] Novo prazo de aceitacao: %d segundos\n", novo_prazo );
        }
        //#########################################################################################################
        // SE COMANDO DESCONHECIODO
        else {
            fprintf( stderr, "[FALHA COMANDO CENTRAL] Comando desconhecido...\n" );
        }
        // FIM DE LOOP DE OPERACAO DA CENTRAL --------------------------------------------------------------------------
    }


    // ORDENA ENCERRAMENTO DAS THREADS
    pthread_mutex_lock( dados.mutex );
    dados.encerra = 1;
    pthread_mutex_unlock( dados.mutex );

    // ACORDA THREAD ATENDIMENTO CENTRAL
    char tipo_msg[TAM_TIPO] = TMSG_CEN_ACORDA;

    if ( write( dados.fd_central_pipe, tipo_msg, TAM_TIPO ) != TAM_TIPO ) {
        fprintf( stderr, "[ATENDIMENTO CENTRAL] Falha a acordar atendimento central\n" );
    }


    // ESPERAR PELAS THREADS
    pthread_join( th_atendimento_central, NULL );
    pthread_join( th_manutencao, NULL );


    // ENCERRAR ATENDIMENTO ESTAFETAS
    for ( int i = 0; i < dados.max_estafetas; ++i ) {
        pthread_mutex_lock( dados.mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$
        Estafeta estafeta = dados.estafetas[i];
        pthread_mutex_unlock( dados.mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$$

        if ( estafeta.estado == EST_LUGAR_VAGO ) { continue; }

        if ( estafeta.estado != EST_SAIU ) {
            // NOTIFICA PROCESSO ESTAFETA
            if ( estafeta.fd_estafeta_le != -1 ) {
                MsgTerminaEst msg_termino = {0};
                strcpy( msg_termino.tipo, TMSG_CEN_TERM );
                strcpy( msg_termino.username, estafeta.username );
                if ( write( estafeta.fd_estafeta_le, &msg_termino, sizeof(msg_termino) ) != sizeof(msg_termino) ) {
                    fprintf( stderr, "[FALHA NO PROGRAMA] Falha ao notificar ESTAFETA %d do encerramento\n", estafeta.id_estafeta );
                }
            }

            pthread_kill( dados.th_estafetas[i], SIGUSR1 );
        }
        pthread_join( dados.th_estafetas[i], NULL );
    }

    encerraCentralPipe( &dados );
    encerraTarifador( &dados );

    pthread_mutex_destroy( dados.mutex );

    return 0;
}


//####################################################################################################################3
//####################################################################################################################3
//####################################################################################################################3
//####################################################################################################################3
//####################################################################################################################3


void configuracaoCentral( DadosCentral* dados_glob, int argc, char** argv ) {
    //##################################################################################################################
    // LEITURA DE ARGUMENTOS / VARS AMBIENTE ###########################################################################

    dados_glob->prazo_aceitacao_pedido = PRAZOACEITA;
    dados_glob->max_estafetas = MAXESTAFETAS > TAM_ARRAY_ESTAFETAS ? TAM_ARRAY_ESTAFETAS : MAXESTAFETAS;
    int flag_argv_prazoaceita = 0;
    int flag_argv_maxestafetas = 0;

    for ( int i = 1; i < argc; i += 2 ) {
        if ( strcmp( argv[i], "-p" ) == 0 ) {
            if ( argv[i + 1] != NULL && atoi( argv[i + 1] ) > 0 ) {
                dados_glob->prazo_aceitacao_pedido = atoi( argv[i + 1] );
                flag_argv_prazoaceita = 1;
            }
            else {
                fprintf( stderr, "[FALHA NO PROGRAMA] Erro na leitura do pvoid_dadosetro '-p'. Valor invalido. A terminar...\n" );
                exit( 1 );
            }
        }
        else if ( strcmp( argv[i], "-m" ) == 0 ) {
            if ( argv[i + 1] != NULL && atoi( argv[i + 1] ) > 0 && atoi( argv[i + 1] ) <= TAM_ARRAY_ESTAFETAS ) {
                dados_glob->max_estafetas = atoi( argv[i + 1] );
                flag_argv_maxestafetas = 1;
            }
            else {
                fprintf( stderr, "[FALHA NO PROGRAMA] Erro na leitura do pvoid_dadosetro '-m'. Valor invalido. A terminar...\n" );
                exit( 1 );
            }
        }
        else {
            fprintf( stderr, "[FALHA NO PROGRAMA] Erro. pvoid_dadosetro desconhecido. A terminar...\n" );
            exit( 1 );
        }
    }

    //##################################################################################################################
    // LE VARS DE AMBIENTE

    //VAR AMB PRAZOACEITA
    if ( !flag_argv_prazoaceita ) {
        char* va_prazoaceita = getenv( "PRAZOACEITA" );
        if ( va_prazoaceita != NULL && atoi( va_prazoaceita ) > 0 ) {
            dados_glob->prazo_aceitacao_pedido = atoi( va_prazoaceita );
        }
        else {
            fprintf( stderr, "[AVISO] Falha na leitura de variavel de ambiente PRAZOACEITA. Atribuido valor por omissao.\n" );
        }
    }

    //VAR AMB MAXESTAFETAS
    if ( !flag_argv_maxestafetas ) {
        char* va_maxestafetas = getenv( "MAXESTAFETAS" );
        if ( va_maxestafetas != NULL && atoi( va_maxestafetas ) > 0 && atoi( va_maxestafetas ) <= TAM_ARRAY_ESTAFETAS ) {
            dados_glob->max_estafetas = atoi( va_maxestafetas );
        }
        else {
            fprintf( stderr, "[AVISO] Erro na leitura de variavel de ambiente MAXESTAFETAS. Atribuido valor por omissao.\n" );
        }
    }
}


void mostraStats( DadosCentral* dados_glob ) {
    pthread_mutex_lock( dados_glob->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$

    fprintf( stdout, "\n+----------------------+----------------------+\n" );
    fprintf( stdout, "|       PEDIDOS        |        TOTAIS        |\n" );
    fprintf( stdout, "+----------------------+----------------------+\n" );
    fprintf( stdout, "| RECEBIDOS            | %20d |\n", dados_glob->info_pedidos.recebidos );
    fprintf( stdout, "| ATRIBUIDOS           | %20d |\n", dados_glob->info_pedidos.atribuidos );
    fprintf( stdout, "| CONCLUIDOS           | %20d |\n", dados_glob->info_pedidos.concluidos );
    fprintf( stdout, "| EXPIRADOS            | %20d |\n", dados_glob->info_pedidos.expirados );
    fprintf( stdout, "| PERDIDOS             | %20d |\n", dados_glob->info_pedidos.perdidos );
    fprintf( stdout, "+----------------------+----------------------+\n\n" );

    fprintf( stdout, "+----------------------+----------------------+\n" );
    fprintf( stdout, "| VALOR TOTAL ENTREGAS | %20.2f |\n", dados_glob->info_pedidos.valor_total_entregas );
    fprintf( stdout, "+----------------------+----------------------+\n" );

    pthread_mutex_unlock( dados_glob->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$
}


void mostraEstafetas( DadosCentral* dados_glob ) {
    pthread_mutex_lock( dados_glob->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$

    for ( int i = 0; i < dados_glob->max_estafetas; ++i ) {
        Estafeta* estafeta = &dados_glob->estafetas[i];

        if ( estafeta->estado == EST_LUGAR_VAGO ||
            estafeta->estado == EST_SAIU ||
            estafeta->fd_estafeta_le == -1 ) {
            continue;
        }

        fprintf( stdout, "\n+----------------------+----------------------+\n" );
        fprintf( stdout, "|       ESTAFETA       | %-20s |\n", estafeta->username );
        fprintf( stdout, "+----------------------+----------------------+\n" );

        if ( estafeta->estado == EST_LIVRE ) {
            fprintf( stdout, "| ESTADO               | LIVRE                |\n" );
        }
        else {
            fprintf( stdout, "| ESTADO               | OCUPADO              |\n" );
        }

        fprintf( stdout, "| ENTREGAS CONCLUIDAS  | %20d |\n", estafeta->entregas_concluidas );
        fprintf( stdout, "| GANHOS ACUMULADOS    | %20.2f |\n", estafeta->ganhos_acumulados );
        fprintf( stdout, "+----------------------+----------------------+\n" );
    }

    pthread_mutex_unlock( dados_glob->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$
}


void mostraPedidos( DadosCentral* dados_glob ) {
    pthread_mutex_lock( dados_glob->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$$$

    fprintf( stdout, "\n+--------+-----------------+-----------------+--------+--------+---------------+---------+----------------------+\n" );
    fprintf( stdout, "| ID     | ORIGEM          | DESTINO         | PESO   | TARIFA | ESTADO        | PRAZO   | ESTAFETA             |\n" );
    fprintf( stdout, "+--------+-----------------+-----------------+--------+--------+---------------+---------+----------------------+\n" );

    for ( int i = 0; i < TAM_ARRAY_PEDIDOS; ++i ) {
        Pedido* pedido = &dados_glob->pedidos[i];

        if ( pedido->estado != PDD_POR_ATRIBUIR &&
            pedido->estado != PDD_EM_CURSO ) {
            continue;
        }

        int tempo_restante = pedido->t_expiracao - time( NULL );

        if ( pedido->estado == PDD_POR_ATRIBUIR && tempo_restante <= 0 ) {
            continue;
        }

        // CAMPOS COMUNS (SEM QUEBRA DE LINHA)
        fprintf( stdout, "| %6d | %-15s | %-15s | %6.2f | %6.2f |",
                 pedido->id, pedido->origem, pedido->destino, pedido->peso, pedido->tarifa );

        if ( pedido->estado == PDD_POR_ATRIBUIR ) {
            fprintf( stdout, " POR ATRIBUIR  | %5d s | %-20s |\n", tempo_restante, "---" );
        }
        else {
            char* username = "---";

            for ( int j = 0; j < dados_glob->max_estafetas; ++j ) {
                if ( dados_glob->estafetas[j].ppedido_atribuido == pedido ) {
                    username = dados_glob->estafetas[j].username;
                    break;
                }
            }
            fprintf( stdout, " EM CURSO      |     --- | %-20s |\n", username );
        }
    }


    fprintf( stdout, "+--------+-----------------+-----------------+--------+--------+---------------+---------+----------------------+\n" );

    pthread_mutex_unlock( dados_glob->mutex ); //$$$$$$$$$$$$$$$$$$$$$$$$$$
}
