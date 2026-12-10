#ifndef ESTRUTURAS_H
#define ESTRUTURAS_H

#define TAM_MAX_STR 100
#define TAM_ARRAY_ESTAFETAS 20
#define TAM_ARRAY_PEDIDOS 30
#define TAM_NOME_LUGAR 16
#define TAM_USERNAME 20
#define TAM_TIPO 12
#define TAM_CORPO 50
#define TAM_CMD 10
#define TAM_FIFO 24

#define INTMIN 2
#define INTMAX 10
#define MAXESTAFETAS 10
#define PRAZOACEITA 30

#define TMP_FILE "./central.lock"
#define TARIFADOR "tarifador"
#define BINDIR "./"

#define CENTRAL_PIPE "./fifo_central"
#define ESTAFETA_PIPE_TEMPLATE "./fifo_estafeta%d_%s"

#define TMSG_PEDIDO "RegPedido"
#define TMSG_ANUNCIO "AnuncioPed"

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

//CODIFICACAO ESTADOS DOS ESTAFETAS
#define LUGARVAGO 0
#define LIVRE 1
#define OCUPADO 2
#define CALOIRO 3

//STRUCTS DE "OBJETOS"
typedef struct{
    int id;
    float tarifa;
    char origem[TAM_NOME_LUGAR];
    char destino[TAM_NOME_LUGAR];
    float peso;
    float distancia;
    int t_expira; //= prazo aceitaçao quando criado = tempo sistema + prazo
    int estado; //ver codificacao estado pedidos
} Pedido;

typedef struct{
    char username[TAM_USERNAME];
    int id_estafeta;
    int estado; // ver codificacao estados estafeta
    char nome_pipe[TAM_FIFO];
    Pedido* ppedido_atribuido;
} Estafeta;

typedef struct{
    int recebidos;
    int atribuidos;
    int por_atribuir;
    int concluidos;
    int expirados;
    int perdidos;
    float valor_total_entregas;
} InfoPedidos;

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
