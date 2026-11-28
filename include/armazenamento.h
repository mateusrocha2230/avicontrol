// =============================================================================
// armazenamento.h - persistência em Preferences (NVS)
// =============================================================================
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "estado.h"

namespace armazenamento {
bool iniciar();
bool carregarConfig(Configuracao& c);       // false = não havia/estava corrompida
bool salvarConfig(const Configuracao& c);
bool carregarContadores(ContadorRele* c, size_t n);
bool salvarContadores(const ContadorRele* c, size_t n);
uint8_t carregarUltimaSemana();
void salvarUltimaSemana(uint8_t semana);
}  // namespace armazenamento
