#ifndef CLION_ESTRUTURAS_H
#define CLION_ESTRUTURAS_H

#define TAMMAXSTR 100
#define TAMARRAESTAFETAS 20
#define TAMARRAYPEDIDOS 30

#define INTMIN 2
#define INTMAX 10
#define MAXESTAFETAS 10
#define PRAZOACEITA 30

#define TMP_FILE "./central.lock"
#define TARIFADOR "tarifador"
#define BINDIR "./"


//CODIFICACAO ESTADOS DOS PEDIDOS
#define POR_ATRIBUIR 0
#define EM_CURSO 1
#define EXPIRADO 2
#define PERDIDO 3
#define CONCLUIDO 4
const char* arr_estados_pedido[] = { "por atribuir", "em curso", "expirado", "perdido", "concluido"};

//STRUCTS DE "OBJETOS"
struct ped {
    int id;
    float valor;
    char origem[15]; // livre= 0, ocupado = 1
    char destino[15];
    float peso;
    float distancia;
    int t_expira; //= prazo aceitaçao quando criado = tempo sistema + prazo
    int estado;
};
typedef struct ped Pedido;

struct estaf {
    int ocupado; // livre= 0, ocupado = 1
    char username[20];
    Pedido* pedido;
};
typedef struct estaf Estafeta;

//STRUCTS DE MENSAGENS
struct msg_pedido {
    char tipo[12];
    char corpo[50];
};
typedef struct msg_pedido MensagemPedido;

struct msg_reg_estaf {
    char tipo[12];
    char username[20];
};
typedef struct msg_reg_estaf MensagemRegEstafeta;


#endif //CLION_ESTRUTURAS_H
