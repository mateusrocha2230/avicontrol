// =============================================================================
// display.h - OLED SSD1306 128x64 (layout do TCC)
// =============================================================================
#pragma once

#include "controle.h"
#include "estado.h"

namespace display {
bool iniciar();
void desenhar(const EstadoSistema& e, avi::Modo modo);
}  // namespace display
