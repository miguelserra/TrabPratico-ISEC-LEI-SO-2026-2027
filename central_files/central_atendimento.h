//
// Created by miguel on 08/12/2026.
//

#ifndef CENTRAL_ATENDIMENTO_H
#define CENTRAL_ATENDIMENTO_H

#include "central.h"


int iniciaCentralPipe( DadosCentral* pdados );
void* atendimentoCentral( void* pdados );
void encerraCentralPipe( DadosCentral* pdados );
void avisaFalhaCentralPipe( int res );

int registaPedido( DadosCentral* pdados, MsgPedido* pmsg );
int registaEstafeta( DadosCentral* pdados, MsgEstafRegisto* pmsg );
void recusaRegistoEstafeta( MsgEstafRegisto* pmsg, int motivo_recusa );
void anunciaPedido( DadosCentral* pdados, Pedido* pedido );

#endif //CENTRAL_ATENDIMENTO_H
