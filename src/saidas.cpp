// =============================================================================
// saidas.cpp - relés e buzzer
// As lâmpadas usam o contato NA: relé desenergizado = lâmpada apagada.
// =============================================================================
#include "saidas.h"

#include <Arduino.h>

#include "config.h"

namespace saidas {

static const uint8_t PINOS[NUM_RELES] = {PINO_RELE_QUENTE, PINO_RELE_FRIA, PINO_RELE_RESERVA};
static avi::EstadoRele reles[NUM_RELES];
static ContadorRele contadores[NUM_RELES];
static uint32_t msAcumulado[NUM_RELES] = {0, 0, 0};
static uint32_t ultimoMs = 0;

static void escrever(uint8_t i, bool ligado) {
  digitalWrite(PINOS[i], ligado ? RELE_ATIVO_EM : RELE_INATIVO_EM);
}

void iniciarDesligado() {
  for (uint8_t i = 0; i < NUM_RELES; i++) {
    // Define o nível ANTES de virar saída, para não haver pulso no relé
    digitalWrite(PINOS[i], RELE_INATIVO_EM);
    pinMode(PINOS[i], OUTPUT);
    digitalWrite(PINOS[i], RELE_INATIVO_EM);
    reles[i] = avi::EstadoRele{};
    contadores[i] = ContadorRele{0, 0};
  }
  digitalWrite(PINO_BUZZER, LOW);
  pinMode(PINO_BUZZER, OUTPUT);
  digitalWrite(PINO_BUZZER, LOW);
  ultimoMs = millis();
}

void aplicar(avi::Saida desejada, bool reserva, uint32_t agoraMs) {
  // Tempo ligado de cada relé
  const uint32_t dt = agoraMs - ultimoMs;
  ultimoMs = agoraMs;
  for (uint8_t i = 0; i < NUM_RELES; i++) {
    if (!reles[i].ligado) continue;
    msAcumulado[i] += dt;
    while (msAcumulado[i] >= 1000UL) {
      msAcumulado[i] -= 1000UL;
      contadores[i].segundosLigado++;
    }
  }

  const bool alvo[NUM_RELES] = {avi::saidaTemQuente(desejada), avi::saidaTemFria(desejada), reserva};
  for (uint8_t i = 0; i < NUM_RELES; i++) {
    if (avi::atualizarRele(reles[i], alvo[i], agoraMs, INTERVALO_MIN_RELE_MS)) {
      escrever(i, reles[i].ligado);
      if (reles[i].ligado) contadores[i].acionamentos++;
    }
  }
}

avi::Saida atual() { return avi::saidaDeReles(reles[RELE_QUENTE].ligado, reles[RELE_FRIA].ligado); }

bool reservaLigada() { return reles[RELE_RESERVA].ligado; }

void buzzer(bool ligado) { digitalWrite(PINO_BUZZER, ligado ? HIGH : LOW); }

void definirContadores(const ContadorRele* c) {
  for (uint8_t i = 0; i < NUM_RELES; i++) contadores[i] = c[i];
}

void obterContadores(ContadorRele* c) {
  for (uint8_t i = 0; i < NUM_RELES; i++) c[i] = contadores[i];
}

}  // namespace saidas
