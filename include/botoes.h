// =============================================================================
// botoes.h - botões táteis com INPUT_PULLUP e debounce (não bloqueante)
// =============================================================================
#pragma once

#include <Arduino.h>

#include "config.h"

class Botao {
 public:
  explicit Botao(uint8_t pino) : pino_(pino) {}

  void iniciar() {
    pinMode(pino_, INPUT_PULLUP);
    estavel_ = ultimo_ = digitalRead(pino_);
    tMudanca_ = millis();
  }

  // true uma única vez a cada aperto (borda de descida, já sem trepidação)
  bool pressionado(uint32_t agoraMs) {
    const int leitura = digitalRead(pino_);
    if (leitura != ultimo_) {
      ultimo_ = leitura;
      tMudanca_ = agoraMs;
    }
    if ((agoraMs - tMudanca_) >= DEBOUNCE_MS && leitura != estavel_) {
      estavel_ = leitura;
      return estavel_ == LOW;
    }
    return false;
  }

 private:
  uint8_t pino_;
  int estavel_ = HIGH;
  int ultimo_ = HIGH;
  uint32_t tMudanca_ = 0;
};
