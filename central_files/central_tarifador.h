//
// Created by miguel on 08/12/2026.
//

#ifndef CENTRAL_TARIFADOR_H
#define CENTRAL_TARIFADOR_H

#include "central.h"

int iniciaTarifador(DadosCentral *pdados);

int calculaTarifa(DadosCentral *pdados, char *args, float *pdistancia, float *ptarifa, int debug_mode);

void encerraTarifador(DadosCentral *dados_glob);

#endif //CENTRAL_TARIFADOR_H
