// =============================================================================
// relogio.h - hora local a partir do RTC DS3231
// A hora é guardada como "epoch local" (segundos desde 01/01/1970 na hora
// local, sem fuso), o mesmo formato usado no histórico.
// =============================================================================
#pragma once

#include <stdint.h>

namespace relogio {
bool iniciar();
void atualizar();          // relê o RTC periodicamente
bool horaValida();
bool rtcPresente();
uint32_t agora();          // epoch local
bool ajustar(uint32_t epochLocal);
float temperaturaRtc();    // sensor interno do DS3231 (diagnóstico)
}  // namespace relogio
