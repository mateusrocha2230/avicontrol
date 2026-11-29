// =============================================================================
// display.cpp - layout:
//   "HH:MM MODO"
//   temperatura grande ("27.4 C" ou "-- C")
//   "UR: 62 %"
//   "Luz: FRIA"
//   "ALERTA: TEMPERATURA" / "ALERTA: SENSOR"
// =============================================================================
#include "display.h"

#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Wire.h>
#include <stdio.h>

#include "config.h"

namespace display {

static Adafruit_SSD1306 oled(OLED_LARGURA, OLED_ALTURA, &Wire, -1);
static bool ok = false;

bool iniciar() {
  ok = oled.begin(SSD1306_SWITCHCAPVCC, OLED_ENDERECO);
  if (!ok) return false;
  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);
  oled.setTextSize(2);
  oled.setCursor(4, 8);
  oled.print("AviControl");
  oled.setTextSize(1);
  oled.setCursor(4, 34);
  oled.print("Firmware " FIRMWARE_VERSAO);
#if MODO_SIMULACAO
  oled.setCursor(4, 48);
  oled.print("MODO SIMULACAO");
#endif
  oled.display();
  return true;
}

void desenhar(const EstadoSistema& e, avi::Modo modo) {
  if (!ok) return;
  char linha[32];
  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);

  // Linha 1: hora e modo
  oled.setTextSize(1);
  oled.setCursor(0, 0);
  if (e.horaValida) {
    const uint32_t s = e.epochLocal % 86400UL;
    snprintf(linha, sizeof(linha), "%02u:%02u %s", (unsigned)(s / 3600), (unsigned)((s / 60) % 60), avi::nomeModo(modo));
  } else {
    snprintf(linha, sizeof(linha), "--:-- %s", avi::nomeModo(modo));
  }
  oled.print(linha);

  // Temperatura grande
  oled.setTextSize(3);
  oled.setCursor(0, 10);
  if (e.temp.valida) {
    snprintf(linha, sizeof(linha), "%.1f C", e.temp.valor);
  } else {
    snprintf(linha, sizeof(linha), "-- C");
  }
  oled.print(linha);

  // Umidade (e indicação de sensor reserva)
  oled.setTextSize(1);
  oled.setCursor(0, 36);
  if (e.umidValida) {
    snprintf(linha, sizeof(linha), "UR: %.0f %%", e.umidade);
  } else {
    snprintf(linha, sizeof(linha), "UR: -- %%");
  }
  oled.print(linha);
  if (e.temp.valida && e.temp.fonte == avi::FonteTemp::DHT22) {
    oled.setCursor(80, 36);
    oled.print("RESERVA");
  }

  // Saída ativa (estado real dos relés)
  oled.setCursor(0, 46);
  snprintf(linha, sizeof(linha), "Luz: %s", avi::nomeSaida(e.saidaAtual));
  oled.print(linha);

  // Alerta
  if (avi::alarmeAtivo(e.alarme)) {
    oled.setCursor(0, 56);
    const char* aviso = "ALERTA: TEMPERATURA";
    if (e.alarme.tipo == avi::TipoAlarme::SENSOR) aviso = "ALERTA: SENSOR";
    else if (e.alarme.tipo == avi::TipoAlarme::TEMP_BAIXA) aviso = "ALERTA: TEMP. BAIXA";
    else if (e.alarme.tipo == avi::TipoAlarme::TEMP_ALTA) aviso = "ALERTA: TEMP. ALTA";
    oled.print(aviso);
  }
  oled.display();
}

}  // namespace display
