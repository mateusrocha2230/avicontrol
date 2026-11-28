// =============================================================================
// sensores.cpp - leitura dos sensores (ou simulação)
// =============================================================================
#include "sensores.h"

#include <Arduino.h>
#include <DHT.h>
#include <DallasTemperature.h>
#include <OneWire.h>
#include <math.h>

#include "config.h"
#include "controle.h"

namespace sensores {

static OneWire oneWire(PINO_DS18B20);
static DallasTemperature ds18b20(&oneWire);
static DHT dht(PINO_DHT22, DHT22);

// Estado da simulação
#if MODO_SIMULACAO
static float simTemp = 24.0f;
static float ruido() { return ((float)(esp_random() % 21) - 10.0f) / 100.0f; }  // ±0,10 °C
#endif
static float simAmbiente = SIM_TEMPERATURA_AMBIENTE;
static bool simFalhaDs = false;
static bool simFalhaDht = false;

void iniciar() {
#if !MODO_SIMULACAO
  ds18b20.begin();
  ds18b20.setResolution(11);  // 0,125 °C, conversão de ~375 ms
  // Primeira conversão bloqueante (apenas no boot) para já ter leitura
  ds18b20.setWaitForConversion(true);
  ds18b20.requestTemperatures();
  ds18b20.setWaitForConversion(false);
  dht.begin();
#endif
}

Bruto ler() {
  Bruto b{};
#if MODO_SIMULACAO
  b.dsOk = !simFalhaDs;
  b.ds = simFalhaDs ? avi::DS18B20_DESCONECTADO : simTemp + ruido();
  b.dhtOk = !simFalhaDht;
  b.dhtT = simFalhaDht ? NAN : simTemp + 0.4f + ruido();
  b.umidOk = !simFalhaDht;
  b.umid = simFalhaDht ? NAN : avi::simularUmidade(simTemp);
#else
  // DS18B20: resultado da conversão pedida no ciclo anterior.
  // getTempCByIndex procura o sensor no barramento a cada chamada, então a
  // sonda volta a funcionar sozinha se for reconectada.
  const float t = ds18b20.getTempCByIndex(0);
  b.ds = t;
  b.dsOk = (t != DEVICE_DISCONNECTED_C);
  ds18b20.requestTemperatures();  // não bloqueia (setWaitForConversion(false))

  const float h = dht.readHumidity();
  const float td = dht.readTemperature();
  b.dhtT = td;
  b.dhtOk = !isnan(td);
  b.umid = h;
  b.umidOk = !isnan(h) && h >= 0.0f && h <= 100.0f;
#endif
  return b;
}

void simular(bool quente, bool fria, float dtSeg) {
#if MODO_SIMULACAO
  simTemp = avi::simularTemperatura(simTemp, quente, fria, dtSeg, simAmbiente);
#else
  (void)quente;
  (void)fria;
  (void)dtSeg;
#endif
}

void alternarFalhaDs() { simFalhaDs = !simFalhaDs; }
void alternarFalhaDht() { simFalhaDht = !simFalhaDht; }
void ajustarAmbiente(float delta) { simAmbiente += delta; }
float ambiente() { return simAmbiente; }

}  // namespace sensores
