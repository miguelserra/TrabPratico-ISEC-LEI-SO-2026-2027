#ifndef CLION_ESTRUTURAS_H
#define CLION_ESTRUTURAS_H

#define TAMMAXSTR 100
#define TAMARRAESTAFETAS 20
#define TAMARRAYPEDIDOS 30
#define TAMNOMELUGAR 15
#define TAMUSERNAME 20
#define TAMTIPO 12
#define TAMCORPO 50


#define INTMIN 2
#define INTMAX 10
#define MAXESTAFETAS 10
#define PRAZOACEITA 30

#define TMP_FILE "./central.lock"
#define TARIFADOR "tarifador"
#define BINDIR "./"


//CODIFICACAO ESTADOS DOS PEDIDOS
#define CONCLUIDO 0
#define EXPIRADO 1
#define PERDIDO 2
#define POR_ATRIBUIR 3
#define EM_CURSO 4
const char* arr_estados_pedido[] = { "concluido", "expirado", "perdido", "por atribuir", "em curso" };

//STRUCTS DE "OBJETOS"
struct ped {
    int id;
    float tarifa;
    char origem[TAMNOMELUGAR]; // livre= 0, ocupado = 1
    char destino[TAMNOMELUGAR];
    float peso;
    float distancia;
    int t_expira; //= prazo aceitaçao quando criado = tempo sistema + prazo
    int estado;
};
typedef struct ped Pedido;

struct estaf {
    int ocupado; // livre= 0, ocupado = 1
    char username[TAMUSERNAME];
    Pedido* pedido;
};
typedef struct estaf Estafeta;

struct stats {
    int recebidos;
    int atribuidos;
    int por_atribuir;
    int concluidos;
    int expirados;
    int perdidos;
    float valor_total_entregas;
};
typedef struct stats StatsDePedidos;


//STRUCTS DE MENSAGENS
struct msg_pedido {
    char tipo[TAMTIPO];
    char corpo[TAMCORPO];
};
typedef struct msg_pedido MensagemPedido;

struct msg_aceita {
    char tipo[TAMTIPO];
    char username[TAMUSERNAME];
    int id_pedido;
};
typedef struct msg_aceita MensagemAceitaPedido;

struct msg_conclui {
    char tipo[TAMTIPO];
    char username[TAMUSERNAME];
    int id_pedido;
};
typedef struct msg_conclui MensagemConcluiPedido;

struct msg_expirado {
    char tipo[TAMTIPO];
    int id_pedido;
};
typedef struct msg_expirado MensagemPedidoExpirado;

struct msg_reg_estaf {
    char tipo[TAMTIPO];
    char username[TAMUSERNAME];
};
typedef struct msg_reg_estaf MensagemRegEstafeta;



#endif //CLION_ESTRUTURAS_H
