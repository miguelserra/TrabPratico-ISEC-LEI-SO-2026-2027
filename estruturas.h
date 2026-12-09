#ifndef ESTRUTURAS_H
#define ESTRUTURAS_H

#define TAM_MAX_STR 100
#define TAM_ARRAY_ESTAFETAS 20
#define TAM_ARRAY_PEDIDOS 30
#define TAM_NOME_LUGAR 15
#define TAM_USERNAME 20
#define TAM_TIPO 12
#define TAM_CORPO 50
#define TAM_CMD 10

#define INTMIN 2
#define INTMAX 10
#define MAXESTAFETAS 10
#define PRAZOACEITA 30

#define TMP_FILE "./central.lock"
#define TARIFADOR "tarifador"
#define BINDIR "./"

#define CENTRAL_PIPE "./fifo_central"
#define ESTAFETA_PIPE_TEMPLATE "./fifo_estafeta%d_%s"

#define TMSG_PEDIDO "Pedido"
#define TMSG_ANUNCIO "Anuncio"

#define TMSG_CEN_REG "RegEst"
#define TMSG_CEN_ATRIBUI "AtribPedido"
#define TMSG_CEN_ESTADO "EstadoEst"
#define TMSG_CEN_GANHOS "GanhosEst"
#define TMSG_CEN_TERM "TerminaEst"

#define TMSG_EST_REG "EstafReg"
#define TMSG_EST_UNREG "EstafDesreg"
#define TMSG_EST_ACEITA "EstafAceita"
#define TMSG_EST_CONCLUI "EstafEntreg"
#define TMSG_EST_ESTADO "EstafEstado"
#define TMSG_EST_GANHOS "EstafGanhos"

//CODIFICACAO ESTADOS DOS PEDIDOS
#define CONCLUIDO 0
#define EXPIRADO 1
#define PERDIDO 2
#define POR_ATRIBUIR 3
#define EM_CURSO 4
const char* arr_estados_pedido[] = {"concluido", "expirado", "perdido", "por atribuir", "em curso"};

//STRUCTS DE "OBJETOS"
typedef struct{
    int id;
    float tarifa;
    char origem[TAM_NOME_LUGAR]; // livre= 0, ocupado = 1
    char destino[TAM_NOME_LUGAR];
    float peso;
    float distancia;
    int t_expira; //= prazo aceitaçao quando criado = tempo sistema + prazo
    int estado;
} Pedido;

typedef struct{
    int ocupado; // livre= 0, ocupado = 1
    char username[TAM_USERNAME];
    int pid;
    Pedido* pedido;
} Estafeta;

typedef struct{
    int recebidos;
    int atribuidos;
    int por_atribuir;
    int concluidos;
    int expirados;
    int perdidos;
    float valor_total_entregas;
} StatsDePedidos;


//STRUCTS DE MENSAGENS
typedef struct{
    char tipo[TAM_TIPO];
    char username[TAM_USERNAME];
    int id_estafeta;
} MsgEstafRegisto;

typedef struct{
    char tipo[TAM_TIPO];
    char username[TAM_USERNAME];
    int aceite;
} MsgConfirmaRegisto;

typedef struct{
    char tipo[TAM_TIPO];
    char username[TAM_USERNAME];
} MsgEstafDesregisto;

typedef struct{
    char tipo[TAM_TIPO];
    char username[TAM_USERNAME];
    int id_pedido;
} MsgEstafAceitaPedido;

typedef struct{
    char tipo[TAM_TIPO];
    char username[TAM_USERNAME];
    int id_pedido;
    int atribuido;
    int estado_pedido;
} MsgAtribuiPedido;

typedef struct{
    char tipo[TAM_TIPO];
    char username[TAM_USERNAME];
} MsgEstafEntregaConcluida;


typedef struct{
    char tipo[TAM_TIPO];
    char username[TAM_USERNAME];
} MsgEstafInfoGanhos;

typedef struct{
    char tipo[TAM_TIPO];
    char username[TAM_USERNAME];
    int tot_entregas_conc;
    float ganhos_acumulados;
} MsgInfoGanhos;


typedef struct{
    char tipo[TAM_TIPO];
    char username[TAM_USERNAME];
} MsgEstafPedeEstado;

typedef struct{
    char tipo[TAM_TIPO];
    char username[TAM_USERNAME];
    int ocupado;
    Pedido pedido;
} MsgInfoEstado;


typedef struct{
    char tipo[TAM_TIPO];
    char corpo[TAM_CORPO];
} MsgPedido;

typedef struct{
    char tipo[TAM_TIPO];
    char username[TAM_USERNAME];
} MsgTerminaEst;

typedef struct{
    char tipo[TAM_TIPO];
    char username[TAM_USERNAME];
    Pedido pedido;
} MsgAnuncio;

typedef struct{
    char tipo[TAM_TIPO];
    int id_pedido;
} MsgPedidoExpirado;


#endif //ESTRUTURAS_H
