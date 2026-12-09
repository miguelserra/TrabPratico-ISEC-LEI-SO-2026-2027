//
// Created by miguel on 08/12/2026.
//

#ifndef CENTRAL_ADMIN_H
#define CENTRAL_ADMIN_H

#include "central.h"

int iniciaTarifador(DadosCentral *dados_glob);

int calculaTarifa(DadosCentral *dados_glob, char *args, float *distancia, float *tarifa);

void encerraTarifador(DadosCentral *dados_glob);

#endif //CENTRAL_ADMIN_H
