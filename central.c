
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

#include "estruturas.h"


void sair(int s, siginfo_t *i, void *v) {
    unlink(TMP_FILE);
}

void separa_frase(char* buffer, char* primeira_palavra) {

    //limpa espacos em branco
    int offset = 0;
    while (buffer[offset] == ' ') offset++;

    strcpy(primeira_palavra, buffer+offset);

    for (int i=offset; i < TAMMAXSTR; ++i) {
        if (!buffer[i]) {
            buffer[0] = '\0';
            break;
        }
        if (buffer[i] == ' ' ) {
            strcpy(buffer, primeira_palavra+(i+1-offset));
            primeira_palavra[i-offset] = '\0';
            break;
        }
    }
}

int conta_params(char* buffer) {
    int i = 0;
    int conta = 0;
    while (i < strlen(buffer)) {
        if (buffer[i]!= ' ') {
            conta++;
            while (i < strlen(buffer) && buffer[i] != ' '){
                i++;
            }
        }
        i++;
    }

    return conta;
}


int main(int argc, char** argv) {

    // VARIAVEIS #######################################################################################################

    int pedidos_ativos = 0;
    int pedidos_expirados = 0;
    int pedidos_concluidos = 0;
    Pedido pedidos[TAMARRAYPEDIDOS];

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
    int maxestafetas = MAXESTAFETAS;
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
            if (argv[i+1] != NULL && atoi(argv[i+1]) > 0) {
                maxestafetas = atoi(argv[i+1]);
                flag_argv_maxestafetas = 1;
            } else {
                fprintf(stderr,"Erro na leitura do parametro '-p'. Valor invalido. A terminar...\n");
                exit(1);
            }
        } else {
            fprintf(stderr,"Erro. Parametro desconhecido. A terminar...\n");
            exit(1);
        }
    }

    //##################################################################################################################
    //LE VARS DE AMBIENTE

    if (!flag_argv_prazoaceita) {
        char* va_prazoaceita = getenv("PRAZOACEITA");
        if (va_prazoaceita != NULL && atoi(va_prazoaceita) > 0){
            prazoaceita = atoi(va_prazoaceita);
        } else {
            fprintf(stderr,"Erro na leitura de variavel de ambiente PRAZOACEITA. Atribuido valor por omissao.\n");
        }
    }

    if (!flag_argv_maxestafetas) {
        char* va_maxestafetas = getenv("MAXESTAFETAS");
        if (va_maxestafetas != NULL && atoi(va_maxestafetas) > 0 && atoi(va_maxestafetas) <= 30){
            maxestafetas = atoi(va_maxestafetas);
        } else {
            fprintf(stderr,"Erro na leitura de variavel de ambiente MAXESTAFETAS. Atribuido valor por omissao.\n");
        }
    }



    //##################################################################################################################
    // VERIFICA LOCK

    if(access(TMP_FILE, F_OK) == 0){
        perror("O SORTEIA ja esta em execucao\n");
        exit(0);
    }

    //METE LOCK
    int fd = open(TMP_FILE, O_CREAT, 0600);
    if(fd==-1){
        perror("Erro a criar o ficheiro .lock\n");
        exit(1);
    }
    close(fd);


    //##################################################################################################################
    //*** PIPES ANONIMOS *** ###########################################################################################

    // FILEDESCRIPTOR DE INPUT
    int fd_central[2];
    if(pipe(fd_central) == -1){
        perror("Erro no pipe entrada");
        return 1;
    }

    // FILEDESCRIPTOR DE OUTPUT
    int fd_tarifador[2];
    if(pipe(fd_tarifador) == -1){
        perror("Erro no pipe saida");
        return 1;
    }

    //##################################################################################################################
    // FORK ############################################################################################################
    pid_t pid = fork();
    if (pid < 0){
        perror("Erro no fork para tarifador");
        exit(1);
    }

    if (pid == 0) {

        //**************************************************************************************************************
        //*** TARIFADOR ************************************************************************************************
        //**************************************************************************************************************

        // FECHA FILE DESCRIPTORS QUE NAO SAO USADOS
        close(fd_central[1]);      //tarifador nao quer falar pelo pipe de saida da Central
        close(fd_tarifador[0]);    //tarifador nao quer ouvir pelo pipe de entrada da Central

        close(0); //fecha stdin tarifador
        dup(fd_central[0]); //substitui pelo recetor do pipe da central
        close(fd_central[0]); //fecha o file descriptor antigo

        // troca o stdout do tarifador para entrada do pipe fd_out para escrever
        close(1); //fecha stdout do tarifador
        dup(fd_tarifador[1]); //substitui pelo emissor do pipe do tarifador
        close(fd_tarifador[1]);  //fecha o file descriptor antigo
        

        execl(path_tarifador, TARIFADOR, NULL);

        perror("Erro no exec do tarifador");
        exit(1);

        //*** FIM TARIFADOR ********************************************************************************************
    }


    //******************************************************************************************************************
    //*** CENTRAL ***
    //******************************************************************************************************************

    // SIGACTION com SIGPIPE
    struct sigaction sa;
    sa.sa_sigaction = sair; //chama sair()
    sa.sa_flags = SA_SIGINFO;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGPIPE, &sa, NULL);

    // FECHA FILE DESCRIPTORS QUE NAO SAO USADOS
    close(fd_central[0]);      //central nao quer ouvir atraves do pipe de saida 
    close(fd_tarifador[1]);    //central nao quer falar atraves do pipe de entrada


    //##################################################################################################################
    // LEITURA DE COMANDOS CENTRAL

    char comando[TAMMAXSTR];
    char buffer[TAMMAXSTR];
    char retstr[TAMMAXSTR];
    int nbytes;

    // LOOP DE OPERAÇAO DA CENTRAL
    while (1) {
        sleep(1);
        fprintf(stdout, "\nInstrucao: ");
        nbytes = read(STDIN_FILENO, buffer, TAMMAXSTR-2);

        if (nbytes < 1 ) continue;

        buffer[nbytes-1] = '\0'; //limpa o \n
        separa_frase(buffer,comando);

        if (strcmp(comando, "encerra") == 0) {
            //##########################################################################################################
            // COMANDO: ENCERRA
            close(fd_central[1]);
            waitpid(pid, NULL,0);
            unlink(TMP_FILE);
            exit(0);

        } else if (strcmp(comando, "stats") == 0) {
            //##########################################################################################################
            // COMANDO: STATS

        } else if (strcmp(comando, "pedido") == 0) {
            //##########################################################################################################
            // COMANDO: PEDIDO

            //verifica se pode aceitar pedidos
            if (pedidos_ativos == TAMARRAYPEDIDOS) {
                fprintf(stderr,"Erro na insercao de pedido: limite maximo de pedidos ativos atingido\n");
                continue;
            }

            int lenbuffer = strlen(buffer);

            //verifica buffer do comando
            buffer[lenbuffer+1] = '\0';
            buffer[lenbuffer] = '\n';

            if (conta_params(buffer) != 3) {
                fprintf(stderr,"Erro no comando pedido -> formato: pedido <origem> <destino> <peso>\n");
                continue;
            }

            //ENVIA PEDIDO PARA TARIFADOR
            nbytes = write(fd_central[1], buffer, lenbuffer+1);

            if(nbytes < 0){
                fprintf(stderr,"Erro no escrever para o tarifador.\n");
                continue;
            }

            //LE REPOSTA DO TARIFADOR
            buffer[0] = '\0';
            while(1){

                nbytes = read(fd_tarifador[0], retstr, sizeof(retstr)-1);

                if (nbytes < 1) {
                    fprintf(stderr,"Erro a ler do tarifador.\n");
                    break;
                }

                retstr[nbytes] = '\0';
                strcat(buffer, retstr);

                if (retstr[nbytes-1] == '\n') {
                    fprintf(stdout, "tarifador respondeu: %s", buffer);
                    break;
                }

                if (strcmp(buffer, "0.0 0.00\n") != 0) {
                    for (int i=0; i<TAMARRAYPEDIDOS; ++i) {
                        if (pedidos->estado > 1) {

                        }
                    }

                };

                //separa_frase(buffer, )
            }
        } else {
            fprintf(stderr,"Comando desconhecido...");
        }

    }


}
