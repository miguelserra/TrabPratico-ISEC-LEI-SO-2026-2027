#include <errno.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <string.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <time.h>
#include <sys/stat.h>

#include "../estruturas.h"

volatile sig_atomic_t encerra = 0;

void sair(int s, siginfo_t *i, void *v) {
    fprintf(stderr,"\n[ENCERRAR] Sinal de termino recebido. A terminar...\n");
    encerra = 1;
}


int main(int argc, char** argv) {

    // VARIAVEIS #######################################################################################################
    Pedido pedidos[TAM_ARRAY_PEDIDOS] = {0};
    Estafeta estafetas[TAM_ARRAY_ESTAFETAS] = {0};
    StatsDePedidos stats_pedidos = {0};


    //##################################################################################################################
    // IMPRIME DE IMEDIATTO NA CONSOLA #################################################################################

    setbuf(stdout, NULL);

    //##################################################################################################################
    // CAMINHO PARA TARIFADOR ##########################################################################################

    char path_tarifador[256];
    if (getenv("BINDIR") != NULL && strlen(getenv("BINDIR")) < 255){
        strcpy(path_tarifador,getenv("BINDIR"));
    } else {
        strcpy(path_tarifador, BINDIR);
        fprintf(stderr,"[AVISO] Falha na leitura de variavel de ambiente BINDIR. Atribuido valor por omissao -> \"./\"\n");
    }

    if (path_tarifador[strlen(path_tarifador)-1] == '/') {
        path_tarifador[strlen(path_tarifador)-1] = '\0';
    }

    if (strlen(path_tarifador) + 1 + strlen(TARIFADOR) > 255) {
        fprintf(stderr,"[FALHA NO PROGRAMA] Erro no caminho do TARIFADOR. Nome do caminho é muito comprido.\n");
        exit(1);
    }

    strcat( strcat(path_tarifador, "/") , TARIFADOR );

    //##################################################################################################################
    // LEITURA DE ARGUMENTOS / VARS AMBIENTE ###########################################################################

    int prazoaceita = PRAZOACEITA;
    int maxestafetas = MAXESTAFETAS > TAM_ARRAY_ESTAFETAS ? TAM_ARRAY_ESTAFETAS : MAXESTAFETAS ;
    int flag_argv_prazoaceita = 0;
    int flag_argv_maxestafetas = 0;

    for (int i = 1; i < argc; i+=2) {
        if (strcmp(argv[i],"-p") == 0) {
            if (argv[i+1] != NULL && atoi(argv[i+1]) > 0) {
                prazoaceita = atoi(argv[i+1]);
                flag_argv_prazoaceita = 1;
            } else {
                fprintf(stderr,"[FALHA NO PROGRAMA] Erro na leitura do parametro '-p'. Valor invalido. A terminar...\n");
                exit(1);
            }
        }
        else if (strcmp(argv[i],"-m") == 0) {
            if (argv[i+1] != NULL && atoi(argv[i+1]) > 0 && atoi(argv[i+1]) <= TAM_ARRAY_ESTAFETAS) {
                maxestafetas = atoi(argv[i+1]);
                flag_argv_maxestafetas = 1;
            } else {
                fprintf(stderr,"[FALHA NO PROGRAMA] Erro na leitura do parametro '-m'. Valor invalido. A terminar...\n");
                exit(1);
            }
        } else {
            fprintf(stderr,"[FALHA NO PROGRAMA] Erro. Parametro desconhecido. A terminar...\n");
            exit(1);
        }
    }

    //##################################################################################################################
    // LE VARS DE AMBIENTE

    //VAR AMB PRAZOACEITA
    if (!flag_argv_prazoaceita) {
        char* va_prazoaceita = getenv("PRAZOACEITA");
        if (va_prazoaceita != NULL && atoi(va_prazoaceita) > 0){
            prazoaceita = atoi(va_prazoaceita);
        } else {
            fprintf(stderr,"[AVISO] Falha na leitura de variavel de ambiente PRAZOACEITA. Atribuido valor por omissao.\n");
        }
    }

    //VAR AMB MAXESTAFETAS
    if (!flag_argv_maxestafetas) {
        char* va_maxestafetas = getenv("MAXESTAFETAS");
        if (va_maxestafetas != NULL && atoi(va_maxestafetas) > 0 && atoi(va_maxestafetas) <= 30){
            maxestafetas = atoi(va_maxestafetas);
        } else {
            fprintf(stderr,"[AVISO] Erro na leitura de variavel de ambiente MAXESTAFETAS. Atribuido valor por omissao.\n");
        }
    }


    //##################################################################################################################
    // LOCK

    //VERIFICA EXISTENCIA DE .LOCK
    if (access(CENTRAL_PIPE, F_OK) == 0) {
        fprintf(stderr,"[FALHA NO PROGRAMA] Uma CENTRAL ja se encontra em execucao. A terminar...\n");
        exit(EXIT_FAILURE);
    }

    if (mkfifo(CENTRAL_PIPE, 0666) == -1) {
        if (errno == EEXIST) {
            fprintf(stderr,"[FALHA NO PROGRAMA] Uma CENTRAL ja se encontra em execucao. A terminar...\n");
        } else {
            perror( "[FALHA NO PROGRAMA] Erro na criacao do Named Pipe CENTRAL_PIPE. A terminar...\n" );
        }
        exit(EXIT_FAILURE);
    }

    int fd = open(CENTRAL_PIPE, O_RDONLY);
    if (fd == -1) {
        perror( "[FALHA NO PROGRAMA] Erro na abertura para leitura do Named Pipe CENTRAL_PIPE\n" );
        unlink(CENTRAL_PIPE);
        exit(EXIT_FAILURE);
    }


    //##################################################################################################################
    // GESTAO DE SINAIS

    struct sigaction sa;
    sa.sa_sigaction = sair; //chama sair()
    sa.sa_flags = SA_SIGINFO;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGPIPE, &sa, NULL);
    sigaction(SIGCHLD, &sa, NULL);

    //##################################################################################################################
    //*** PIPES ANONIMOS *** ###########################################################################################

    // FILEDESCRIPTOR DE PEDIDOS DA CENTRAS
    int fd_central[2];
    if(pipe(fd_central) == -1){
        perror( "[FALHA NO PROGRAMA] Erro na criacao do Pipe Anonimo CENTRAL-->TARIFADOR. A terminar...\n" );
        unlink(CENTRAL_PIPE);
        exit(EXIT_FAILURE);
    }

    // FILEDESCRIPTOR DE OUTPUT
    int fd_tarifador[2];
    if(pipe(fd_tarifador) == -1){
        perror( "[FALHA NO PROGRAMA] Erro na criacao do Pipe Anonimo TARIFADOR-->CENTRAL. A terminar...\n" );
        unlink(CENTRAL_PIPE);
        exit(EXIT_FAILURE);
    }

    //##################################################################################################################
    // FORK ############################################################################################################
    pid_t pid = fork();
    if (pid < 0){
        perror( "[FALHA NO PROGRAMA] Erro na criacao de FORK para TARIFADOR. A terminar...\n" );
        unlink(CENTRAL_PIPE);
        exit(EXIT_FAILURE);
    }

    if (pid == 0) {

        //**************************************************************************************************************
        //*** TARIFADOR ************************************************************************************************
        //**************************************************************************************************************

        // FECHA FILE DESCRIPTORS QUE NAO SAO USADOS
        close(fd_central[1]);      //tarifador nao quer falar pelo pipe de saida da Central
        close(fd_tarifador[0]);    //tarifador nao quer ouvir pelo pipe de entrada da Central

        // SUBSTITUI STDIN DO PROCESSO PELO PIPE DE ENVIO DE PEDIDOS DA CENTRAL
        close(0); //fecha stdin tarifador
        dup(fd_central[0]); //substitui pelo recetor do pipe da central
        close(fd_central[0]); //fecha o file descriptor antigo

        // SUBSTITUI STDOUT DO PROCESSO PELO PIPE DE RESPOSTA DO TARIFADOR
        close(1); //fecha stdout do tarifador
        dup(fd_tarifador[1]); //substitui pelo emissor do pipe do tarifador
        close(fd_tarifador[1]);  //fecha o file descriptor antigo

        //
        execl(path_tarifador, TARIFADOR, NULL);

        perror( "[FALHA NO PROGRAMA] Erro na execucao do TARIFADOR\n" );
        exit(EXIT_FAILURE);

        //*** FIM TARIFADOR ********************************************************************************************
    }


    //******************************************************************************************************************
    //*** CENTRAL ***
    //******************************************************************************************************************

    // FECHA FILE DESCRIPTORS QUE NAO SAO USADOS
    close(fd_central[0]);      //central nao quer ouvir atraves do pipe de saida
    close(fd_tarifador[1]);    //central nao quer falar atraves do pipe de entrada

    //##################################################################################################################
    // LEITURA DE COMANDOS ADMIN -> CENTRAL

    int nbytes;
    char comando[10];
    char buffer[TAM_MAX_STR];
    char args[TAM_MAX_STR];
    char retstr[TAM_MAX_STR];
    char origem[TAM_NOME_LUGAR];
    char destino[TAM_NOME_LUGAR];
    float peso;
    float tarifa;
    float distancia;

    // LOOP DE OPERACAO DA CENTRAL -------------------------------------------------------------------------------------
    while (!encerra) {

        //LEITURA DA INSTRUCAO
        sleep(1);
        fprintf(stdout, "\nInstrucao: ");
        nbytes = read(STDIN_FILENO, buffer, TAM_MAX_STR-2);

        //VALIDA E REMOVE \n
        if (nbytes < 1 ) continue;
        buffer[nbytes-1] = '\0'; //limpa o \n

        //SEPARA COMANDO DOS ARGS
        comando[0] = '\0';
        args[0] = '\0';
        sscanf(buffer,"%9s %[^\n]", comando, args);

        if (strcmp(comando, "encerra") == 0) {//########################################################################
            if (strlen(args) > 0) {
                fprintf(stderr, "Comando encerra nao recebe argumentos.\n");
                continue;
            }
            encerra = 1;
            break;
        }
        else if (strcmp(comando, "stats") == 0) //######################################################################
        {
            if (strlen(args) > 0) {
                fprintf(stderr, "Comando stats nao recebe argumentos.\n");
                continue;
            }

            fprintf(stdout, "\n+--------------+----------+\n");
            fprintf(stdout, "|   PEDIDOS    |  TOTAIS  |\n");
            fprintf(stdout, "+--------------+----------+\n");
            fprintf(stdout, "|  RECEBIDOS   |   %3d    |\n", stats_pedidos.recebidos);
            fprintf(stdout, "|  ATRIBUIDOS  |   %3d    |\n", stats_pedidos.atribuidos);
            fprintf(stdout, "|  CONCLUIDOS  |   %3d    |\n", stats_pedidos.concluidos);
            fprintf(stdout, "|  EXPIRADOS   |   %3d    |\n", stats_pedidos.expirados);
            fprintf(stdout, "|  PERDIDOS    |   %3d    |\n", stats_pedidos.perdidos);
            fprintf(stdout, "+--------------+----------+\n\n");

            fprintf(stdout, "+-------------------------+----------+\n");
            fprintf(stdout, "| VALOR TOTAL EM ENTREGAS |  %6.2f  |\n", stats_pedidos.valor_total_entregas);
            fprintf(stdout, "+-------------------------+----------+\n");

        }
        else if (strcmp(comando, "pedido") == 0) //#####################################################################
        {
            stats_pedidos.recebidos++;

            // VERIFICA SE PODE ACEITAR PEDIDOS
            if ( stats_pedidos.por_atribuir + stats_pedidos.atribuidos == TAM_ARRAY_PEDIDOS) {
                fprintf(stderr,"PEDIDO RECUSADO: atingido o limite maximo de pedidos ativos.\n");
                continue;
            }

            // LE E VALIDA ARGUMENTOS
            if (sscanf(args, "%14s %14s %f %[^\n]", origem, destino, &peso, buffer) != 3) {
                fprintf(stderr,"PEDIDO ANULADO: Erro no comando pedido -> formato: pedido <origem> <destino> <peso>.\n");
                continue;
            }

            // ENVIA PEDIDO PARA TARIFADOR
            int len_args = strlen(args);
            args[len_args] = '\n';
            args[len_args+1] = '\0';
            nbytes = write(fd_central[1], args, len_args+1);

            if(nbytes < 0){
                fprintf(stderr,"PEDIDO ANULADO: Erro no escrever para o tarifador.\n");
                continue;
            }

            // LE REPOSTA DO TARIFADOR
            buffer[0] = '\0';
            while(1) {
                nbytes = read(fd_tarifador[0], retstr, sizeof(retstr)-1);

                if (nbytes < 1) {
                    fprintf(stderr,"Erro a ler do tarifador.\n");
                    break;
                }

                retstr[nbytes] = '\0';
                strncat(buffer, retstr,nbytes);

                if (retstr[nbytes-1] == '\n') {
                    fprintf(stdout, "* tarifador respondeu: %s", buffer);
                    break;
                }
            }

            if (sscanf(buffer,"%f %f", &distancia, &tarifa) != 2 || strcmp(buffer, "0.0 0.00\n") == 0 ) {
                fprintf(stderr,"PEDIDO ANULADO: Erro no calculo da tarifa.\n");
                continue;
            }


            for (int i=0; i<TAM_ARRAY_PEDIDOS; ++i) {

                if (pedidos[i].estado < POR_ATRIBUIR) { // estado < POR_ATRIBUIR -> pedidos terminados/expirados

                    pedidos[i].estado = POR_ATRIBUIR;
                    pedidos[i].id = 9999;
                    pedidos[i].distancia = distancia;
                    pedidos[i].tarifa = tarifa;
                    pedidos[i].peso = peso;
                    pedidos[i].t_expira = time(NULL) + prazoaceita;
                    strncpy(pedidos[i].origem,origem, TAM_NOME_LUGAR);
                    strncpy(pedidos[i].destino,destino, TAM_NOME_LUGAR);

                    stats_pedidos.por_atribuir++;
                    break;
                }
            }


        }
        else //#########################################################################################################
        {
            fprintf(stderr,"Comando desconhecido...");
        }
        // FIM DE LOOP DE OPERACAO DA CENTRAL --------------------------------------------------------------------------
    }

    close(fd_central[1]);
    waitpid(pid, NULL,0);

    unlink(TMP_FILE);

    return 0;

}
