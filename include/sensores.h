// =============================================================================
// sensores.h - DS18B20 (principal) e DHT22 (umidade e reserva)
// =============================================================================
#pragma once

#include <stdint.h>

namespace sensores {

struct Bruto {
  bool dsOk;
  float ds;
  bool dhtOk;
  float dhtT;
  bool umidOk;
  float umid;
};

void iniciar();
// Não bloqueante: lê a conversão anterior do DS18B20 e já pede a próxima.
// Deve ser chamada a cada 2 s.
Bruto ler();

// Simulação (só tem efeito com MODO_SIMULACAO = 1)
void simular(bool quente, bool fria, float dtSeg);
void alternarFalhaDs();
void alternarFalhaDht();
void ajustarAmbiente(float delta);
float ambiente();

}  // namespace sensores
