// =============================================================================
// alarme.h - estado do alarme, buzzer e lista de eventos de alarme
// =============================================================================
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "controle.h"

constexpr uint32_t ALARME_FIM_EM_CURSO = 0;
constexpr uint32_t ALARME_FIM_INTERROMPIDO = 0xFFFFFFFFUL;  // houve queda de energia

struct EventoAlarme {
  uint32_t inicio;  // epoch local (0 = relógio sem hora)
  uint32_t fim;     // ALARME_FIM_EM_CURSO / ALARME_FIM_INTERROMPIDO / epoch
  uint8_t tipo;     // avi::TipoAlarme
  uint8_t reservado[3];
};

namespace alarme {
void iniciar();
void atualizar(bool tempValida, float temp, avi::Faixa f, uint32_t epochLocal, uint32_t agoraMs);
// Grava os eventos na flash (no máximo 1x/min, ou já se forcar = true)
void periodico(uint32_t agoraMs, bool forcar = false);
bool silenciar();
const avi::EstadoAlarme& estado();
void atualizarBuzzer(uint32_t agoraMs);
// Copia os eventos (mais recente primeiro). Seguro para chamar do servidor web.
size_t copiarEventos(EventoAlarme* destino, size_t max);
}  // namespace alarme
