// =============================================================================
// historico.h - registros a cada 5 min em buffer circular (RAM + LittleFS)
// =============================================================================
#pragma once

#include <stdint.h>

struct __attribute__((packed)) Registro {
  uint32_t epoch;   // epoch local
  int16_t temp10;   // temperatura x10 (HIST_TEMP_INVALIDA = sem leitura)
  uint8_t umid;     // % (HIST_UMID_INVALIDA = sem leitura)
  uint8_t flags;    // ver HF_*
};
static_assert(sizeof(Registro) == 8, "Registro deve ter 8 bytes");

constexpr int16_t HIST_TEMP_INVALIDA = -32768;
constexpr uint8_t HIST_UMID_INVALIDA = 255;

// Bits de "flags"
constexpr uint8_t HF_SAIDA_MASCARA = 0x03;  // bits 0-1: avi::Saida
constexpr uint8_t HF_MODO_DESLOC = 2;       // bits 2-3: avi::Modo
constexpr uint8_t HF_ALARME = 0x10;         // bit 4: alarme ativo
constexpr uint8_t HF_SENSOR_RESERVA = 0x20; // bit 5: temperatura do DHT22
constexpr uint8_t HF_RELE_RESERVA = 0x40;   // bit 6: relé reserva ligado

namespace historico {
bool iniciar();                       // carrega o arquivo (ou cria vazio)
void registrar(const Registro& r);    // laço de controle; grava em blocos
void gravarPendentes();               // força a gravação (antes de reiniciar)
// Leitura segura a partir de outra tarefa (servidor web)
void intervalo(uint32_t& seqInicio, uint32_t& seqFim);  // [inicio, fim)
bool ler(uint32_t seq, Registro& r);
uint16_t quantidade();
}  // namespace historico
