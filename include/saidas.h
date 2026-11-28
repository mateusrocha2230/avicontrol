// =============================================================================
// saidas.h - relés (com proteção de tempo mínimo) e buzzer
// =============================================================================
#pragma once

#include "controle.h"
#include "estado.h"

namespace saidas {
// Deve ser a PRIMEIRA chamada do setup(): todos os relés desligados.
void iniciarDesligado();
// Aplica a saída desejada respeitando 30 s entre trocas de cada relé.
void aplicar(avi::Saida desejada, bool reserva, uint32_t agoraMs);
avi::Saida atual();
bool reservaLigada();
void buzzer(bool ligado);
void definirContadores(const ContadorRele* c);
void obterContadores(ContadorRele* c);
}  // namespace saidas
