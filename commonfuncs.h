//
// Created by miguel on 08/12/2026.
//

#ifndef COMMONFUNCS_H
#define COMMONFUNCS_H


extern const char* arr_estados_pedido[];

int recebeBytes(int fd, char* msg_recebida, int TAM_ESPERADO);
void reconstroiMsg(char* tipo_msg, char* corpo_msg, void* msg_completa, int TAM_MSG);
int recebeCorpoMsg(int fd, char* tipo_msg, void* msg, int TAM_MSG);
void avisaFalhaPipeEstafeta( int res );

#endif //COMMONFUNCS_H
