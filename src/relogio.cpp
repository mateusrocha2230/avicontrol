// =============================================================================
// relogio.cpp - DS3231 + relógio de software (millis) entre as leituras
// =============================================================================
#include "relogio.h"

#include <Arduino.h>
#include <RTClib.h>
#include <math.h>

namespace relogio {

static RTC_DS3231 rtc;
static bool presente = false;
static bool valida = false;
static uint32_t baseEpoch = 0;
static uint32_t baseMs = 0;
static uint32_t ultimaLeituraMs = 0;
static float tempRtc = NAN;

static bool lerRtc() {
  const DateTime n = rtc.now();
  // Leitura absurda (barramento com falha, por exemplo): ignora
  if (n.year() < 2024 || n.year() > 2099) return false;
  baseEpoch = n.unixtime();
  baseMs = millis();
  valida = true;
  tempRtc = rtc.getTemperature();
  return true;
}

bool iniciar() {
  presente = rtc.begin();
  if (!presente) return false;
  // Se a bateria do RTC acabou, a hora não é confiável até ser acertada
  if (!rtc.lostPower()) lerRtc();
  ultimaLeituraMs = millis();
  return true;
}

void atualizar() {
  if (!presente) return;
  const uint32_t agoraMs = millis();
  if (agoraMs - ultimaLeituraMs < 10000UL) return;
  ultimaLeituraMs = agoraMs;
  if (valida || !rtc.lostPower()) lerRtc();
}

bool horaValida() { return valida; }
bool rtcPresente() { return presente; }

uint32_t agora() {
  if (!valida) return 0;
  return baseEpoch + (millis() - baseMs) / 1000UL;
}

bool ajustar(uint32_t epochLocal) {
  if (presente) rtc.adjust(DateTime(epochLocal));  // também limpa o aviso de falta de energia
  baseEpoch = epochLocal;
  baseMs = millis();
  valida = true;
  return presente;
}

float temperaturaRtc() { return tempRtc; }

}  // namespace relogio
