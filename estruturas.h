//
// Created by miguel on 08/11/2026.
//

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


struct msg {
    char tipo[12];
    char corpo[50];
};
typedef struct msg Mensagem;


#define POR_ATRIBUIR 0
#define EXPIRADO 1
#define EM_CURSO 2
#define PERDIDO 3
#define CONCLUIDO 4
const char* arr_estados_pedido[] = { "por atribuir", "expirado", "em curso", "perdido", "concluido"};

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
    Pedido* pedido;
};
typedef struct estaf Estafeta;



#endif //CLION_ESTRUTURAS_H
