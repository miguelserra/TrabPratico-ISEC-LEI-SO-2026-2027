
/*
Neste checkpoint não existem ainda estafetas, geradores nem named pipes. Toda a interação é feita no terminal
da central, e o que se avalia é a gestão de processos, a interação com o tarifador, e a leitura e validação de
comandos. Se houver sinais, estes são também vistos aqui.

● Planear e definir as estruturas de dados responsáveis por gerir as definições de funcionamento na central
e no estafeta, incluindo as estruturas de todas as mensagens previstas e o campo de tipo comum a todas.
Definir os header files com as constantes simbólicas que registem os valores por omissão comuns e
específicos de cada programa.

● Obter os parâmetros de funcionamento da central a partir das variáveis de ambiente e dos argumentos
opcionais -p e -m, refletindo-os nas estruturas de dados.

● Lançar o tarifador, mantê-lo em execução durante toda a execução da central e comunicar com ele nos
dois sentidos central -> tarifador, e tarifador -> central.

● Implementar o comando para debug pedido <origem> <destino> <peso>, escrito pelo administrador no
terminal da central, que simula a chegada de um pedido: a central tarifa-o através do tarifador e mostra o
resultado. Este comando mantém-se na versão final do trabalho como ferramenta de teste e de depuração.

● Iniciar a consola de administração, implementando a leitura e validação dos comandos e respetivos
parâmetros, e a implementação completa dos comandos stats e encerra.

● Garantir a verificação de instância única e a terminação ordeira, incluindo mandar terminar o tarifador,
esperar por ele sem deixar processos pendurados e libertar os recursos criados.

● makefile com os targets descritos atrás, apenas para os programas entregues nesta fase.
*/

#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <string.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <time.h>

#include "estruturas.h"

volatile sig_atomic_t encerra = 0;

void sair(int s, siginfo_t *i, void *v) {
    fprintf(stderr,"\nSinal de termino recebido. A terminar...\n");
    encerra = 1;
}


int main(int argc, char** argv) {

    // VARIAVEIS #######################################################################################################
    Pedido pedidos[TAMARRAYPEDIDOS] = {0};
    StatsDePedidos stats_pedidos = {0};

    int num_estafetas = 0;
    Estafeta estafetas[TAMARRAESTAFETAS];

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
        fprintf(stderr,"Erro na leitura de variavel de ambiente BINDIR. Atribuido valor por omissao -> \"./\"\n");
    }

    if (path_tarifador[strlen(path_tarifador)-1] == '/') {
        path_tarifador[strlen(path_tarifador)-1] = '\0';
    }

    if (strlen(path_tarifador) + 1 + strlen(TARIFADOR) > 255) {
        fprintf(stderr,"Erro no caminho do TARIFADOR. Nome do caminho é muito comprido.\n");
        exit(1);
    }

    strcat( strcat(path_tarifador, "/") , TARIFADOR );

    //##################################################################################################################
    // LEITURA DE ARGUMENTOS / VARS AMBIENTE ###########################################################################

    int prazoaceita = PRAZOACEITA;
    int maxestafetas = MAXESTAFETAS > TAMARRAESTAFETAS ? TAMARRAESTAFETAS : MAXESTAFETAS ;
    int flag_argv_prazoaceita = 0;
    int flag_argv_maxestafetas = 0;

    for (int i = 1; i < argc; i+=2) {
        if (strcmp(argv[i],"-p") == 0) {
            if (argv[i+1] != NULL && atoi(argv[i+1]) > 0) {
                prazoaceita = atoi(argv[i+1]);
                flag_argv_prazoaceita = 1;
            } else {
                fprintf(stderr,"Erro na leitura do parametro '-p'. Valor invalido. A terminar...\n");
                exit(1);
            }
        }
        else if (strcmp(argv[i],"-m") == 0) {
            if (argv[i+1] != NULL && atoi(argv[i+1]) > 0 && atoi(argv[i+1]) <= TAMARRAESTAFETAS) {
                maxestafetas = atoi(argv[i+1]);
                flag_argv_maxestafetas = 1;
            } else {
                fprintf(stderr,"Erro na leitura do parametro '-m'. Valor invalido. A terminar...\n");
                exit(1);
            }
        } else {
            fprintf(stderr,"Erro. Parametro desconhecido. A terminar...\n");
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
            fprintf(stderr,"Erro na leitura de variavel de ambiente PRAZOACEITA. Atribuido valor por omissao.\n");
        }
    }

    //VAR AMB MAXESTAFETAS
    if (!flag_argv_maxestafetas) {
        char* va_maxestafetas = getenv("MAXESTAFETAS");
        if (va_maxestafetas != NULL && atoi(va_maxestafetas) > 0 && atoi(va_maxestafetas) <= 30){
            maxestafetas = atoi(va_maxestafetas);
        } else {
            fprintf(stderr,"Erro na leitura de variavel de ambiente MAXESTAFETAS. Atribuido valor por omissao.\n");
        }
    }



    //##################################################################################################################
    // LOCK

    //VERIFICA EXISTENCIA DE .LOCK
    if(access(TMP_FILE, F_OK) == 0){
        perror("A CENTRAL ja esta em execucao\n");
        exit(0);
    }

    //CRIA O .LOCK
    int fd = open(TMP_FILE, O_CREAT, 0600);
    if(fd==-1){
        perror("Erro a criar o ficheiro .lock\n");
        unlink(TMP_FILE);
        exit(1);
    }
    close(fd);

    //##################################################################################################################
    // GESTAO DE SINAIS

    struct sigaction sa;
    sa.sa_sigaction = sair; //chama sair()
    sa.sa_flags = SA_SIGINFO;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGPIPE, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    //##################################################################################################################
    //*** PIPES ANONIMOS *** ###########################################################################################

    // FILEDESCRIPTOR DE PEDIDOS DA CENTRAS
    int fd_central[2];
    if(pipe(fd_central) == -1){
        perror("Erro na criacao do pipe de pedidos da CENTRAL");
        unlink(TMP_FILE);
        exit(1);
    }

    // FILEDESCRIPTOR DE OUTPUT
    int fd_tarifador[2];
    if(pipe(fd_tarifador) == -1){
        perror("Erro na criacao do pipe de resposta do TARIFADOR");
        unlink(TMP_FILE);
        exit(1);
    }

    //##################################################################################################################
    // FORK ############################################################################################################
    pid_t pid = fork();
    if (pid < 0){
        perror("Erro no fork para o processo do TARIFADOR");
        unlink(TMP_FILE);
        exit(1);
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

        perror("Erro no exec do tarifador");
        exit(1);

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
    char buffer[TAMMAXSTR];
    char args[TAMMAXSTR];
    char retstr[TAMMAXSTR];
    char origem[TAMNOMELUGAR];
    char destino[TAMNOMELUGAR];
    float peso;
    float tarifa;
    float distancia;

    // LOOP DE OPERACAO DA CENTRAL -------------------------------------------------------------------------------------
    while (!encerra) {

        //LEITURA DA INSTRUCAO
        sleep(1);
        fprintf(stdout, "\nInstrucao: ");
        nbytes = read(STDIN_FILENO, buffer, TAMMAXSTR-2);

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
            if ( stats_pedidos.por_atribuir + stats_pedidos.atribuidos == TAMARRAYPEDIDOS) {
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


            for (int i=0; i<TAMARRAYPEDIDOS; ++i) {

                if (pedidos[i].estado < POR_ATRIBUIR) { // estado < POR_ATRIBUIR -> pedidos terminados/expirados

                    pedidos[i].estado = POR_ATRIBUIR;
                    pedidos[i].id = 9999;
                    pedidos[i].distancia = distancia;
                    pedidos[i].tarifa = tarifa;
                    pedidos[i].peso = peso;
                    pedidos[i].t_expira = time(NULL) + prazoaceita;
                    strncpy(pedidos[i].origem,origem, TAMNOMELUGAR);
                    strncpy(pedidos[i].destino,destino, TAMNOMELUGAR);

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
