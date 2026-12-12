#ifndef ESTRUTURAS_H
#define ESTRUTURAS_H

#define TAM_MAX_STR 100
#define TAM_ARRAY_ESTAFETAS 20
#define MAX_PEDIDOS_POR_ATRIBUIR 30
#define TAM_ARRAY_PEDIDOS (TAM_ARRAY_ESTAFETAS+MAX_PEDIDOS_POR_ATRIBUIR)
#define TAM_NOME_LUGAR 16
#define TAM_USERNAME 20
#define TAM_TIPO 12
#define TAM_CORPO 50
#define TAM_CMD 10
#define TAM_NOME_FIFO 100

#define INTMIN 2
#define INTMAX 10
#define MAXESTAFETAS 10
#define PRAZOACEITA 30

#define TMP_FILE "./central.lock"
#define TARIFADOR "tarifador"
#define BINDIR "./"

#define ESTAF_PIPE_INP_TEMPL "./fifo_estafeta%d_INP"
#define ESTAF_PIPE_OUT_TEMPL "./fifo_estafeta%d_OUT"

#define TMSG_PEDIDO "pedido" //definido no enunciado
#define TMSG_ANUNCIO "AnuncioPed"

#define TMSG_CEN_REG "RegEst"
#define TMSG_CEN_ATRIBUI "AtribPedido"
#define TMSG_CEN_ESTADO "EstadoEst"
#define TMSG_CEN_GANHOS "GanhosEst"
#define TMSG_CEN_TERM "TerminaEst"
#define TMSG_CEN_ACORDA "AcordaCen"

#define TMSG_EST_REG "RegistoEst" //definido no enunciado
#define TMSG_EST_UNREG "EstafDesreg"
#define TMSG_EST_ACEITA "EstafAceita"
#define TMSG_EST_CONCLUI "EstafEntreg"
#define TMSG_EST_ESTADO "EstafEstado"
#define TMSG_EST_GANHOS "EstafGanhos"

//CODIFICACAO ESTADOS DOS PEDIDOS
#define PDD_CONCLUIDO 0
#define PDD_EXPIRADO 1
#define PDD_PERDIDO 2
#define PDD_POR_ATRIBUIR 3
#define PDD_EM_CURSO 4

//CODIFICACAO ESTADOS DOS ESTAFETAS
#define EST_LUGAR_VAGO 0
#define EST_LIVRE 1
#define EST_OCUPADO 2
#define EST_SAIU 3

//CODIFICACAO DO REGISTO ESTAFETAS
#define REG_ACEITE 0
#define REG_USERNAME_DUP 1
#define REG_SEM_VAGAS 2

//STRUCTS DE "OBJETOS"
typedef struct{
    int id;
    float tarifa;
    char origem[TAM_NOME_LUGAR];
    char destino[TAM_NOME_LUGAR];
    float peso;
    float distancia;
    int t_expiracao; //= prazo aceitaçao quando criado = tempo sistema + prazo
    int estado; //ver codificacao estado pedidos
} Pedido;

typedef struct{
    char username[TAM_USERNAME];
    int id_estafeta;
    int estado; // ver codificacao estados estafeta
    int fd_estafeta_le;
    char pipe_le[TAM_NOME_FIFO];
    char pipe_escreve[TAM_NOME_FIFO];
    int entregas_concluidas;
    float ganhos_acumulados;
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
    int entregas_concluidas;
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
} MsgAnuncioPedido;



#endif //ESTRUTURAS_H
