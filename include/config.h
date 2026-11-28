// =============================================================================
// config.h - pinos, constantes de hardware e parâmetros fixos do AviControl
// =============================================================================
// ATENÇÃO: os pinos abaixo seguem o projeto de hardware do TCC.
// Não altere sem atualizar o esquema elétrico e a tabela do README.
// =============================================================================
#pragma once

#include <Arduino.h>

// ----------------------------------------------------------------------------
// Versão do firmware
// ----------------------------------------------------------------------------
#define FIRMWARE_VERSAO "1.0.0"

// ----------------------------------------------------------------------------
// Simulação: 1 = gera temperatura/umidade simuladas (testes sem sensores).
// Pode ser definido no platformio.ini (ambiente esp32dev_simulacao).
// ----------------------------------------------------------------------------
#ifndef MODO_SIMULACAO
#define MODO_SIMULACAO 0
#endif

// ----------------------------------------------------------------------------
// Pinos (ESP32 DevKit V1, 30 pinos)
// ----------------------------------------------------------------------------
constexpr uint8_t PINO_DS18B20 = 4;     // 1-Wire, 4,7 kΩ ao 3,3 V
constexpr uint8_t PINO_DHT22 = 27;      // DHT22/AM2302, 10 kΩ
constexpr uint8_t PINO_SDA = 21;        // I2C: OLED SSD1306 + RTC DS3231
constexpr uint8_t PINO_SCL = 22;
constexpr uint8_t PINO_RELE_QUENTE = 26;  // IN1 - halógenas (iluminam e aquecem)
constexpr uint8_t PINO_RELE_FRIA = 25;    // IN2 - LEDs 6500 K
constexpr uint8_t PINO_RELE_RESERVA = 33; // IN3 - reserva (futuro ventilador)
constexpr uint8_t PINO_BOTAO_MODO = 32;   // INPUT_PULLUP, pressionado = LOW
constexpr uint8_t PINO_BOTAO_SELECAO = 14;
constexpr uint8_t PINO_BUZZER = 13;       // buzzer ativo via BC547 (HIGH = toca)

// ----------------------------------------------------------------------------
// Relés: muitos módulos com optoacoplador acionam em nível BAIXO.
// Se o seu módulo aciona em nível ALTO, troque para HIGH.
// ----------------------------------------------------------------------------
constexpr uint8_t RELE_ATIVO_EM = LOW;
constexpr uint8_t RELE_INATIVO_EM = (RELE_ATIVO_EM == LOW) ? HIGH : LOW;

// ----------------------------------------------------------------------------
// Periféricos I2C
// ----------------------------------------------------------------------------
constexpr uint8_t OLED_ENDERECO = 0x3C;
constexpr uint8_t OLED_LARGURA = 128;
constexpr uint8_t OLED_ALTURA = 64;

// ----------------------------------------------------------------------------
// Temporizações (ms)
// ----------------------------------------------------------------------------
constexpr uint32_t INTERVALO_CICLO_MS = 2000;          // leitura/decisão
constexpr uint32_t INTERVALO_MIN_RELE_MS = 30000;      // proteção dos relés
constexpr uint32_t DEBOUNCE_MS = 50;
constexpr uint32_t BUZZER_BIPE_MS = 200;               // bipe de 200 ms...
constexpr uint32_t BUZZER_PERIODO_MS = 2000;           // ...a cada 2 s
constexpr uint32_t INTERVALO_HISTORICO_S = 300;        // registro a cada 5 min
constexpr uint32_t INTERVALO_SALVAR_CONTADORES_MS = 10UL * 60UL * 1000UL;
constexpr uint32_t WATCHDOG_TIMEOUT_S = 8;

// ----------------------------------------------------------------------------
// Histórico (buffer circular no LittleFS)
// 8 dias x 288 registros/dia = 2304 registros de 8 bytes (~18 KB)
// Gravação em blocos de 6 registros (30 min) para poupar a flash.
// ----------------------------------------------------------------------------
constexpr uint16_t HISTORICO_CAPACIDADE = 2304;
constexpr uint8_t HISTORICO_BLOCO = 6;
constexpr uint8_t ALARMES_CAPACIDADE = 50;

// ----------------------------------------------------------------------------
// Lâmpadas por circuito (para o cálculo de consumo)
// ----------------------------------------------------------------------------
constexpr uint8_t LAMPADAS_POR_CIRCUITO = 2;

// ----------------------------------------------------------------------------
// Rede
// ----------------------------------------------------------------------------
#define WIFI_AP_SSID "Galinheiro-TCC"
#define WIFI_AP_SENHA_PADRAO "galinha123"   // mínimo de 8 caracteres (WPA2)
#define APP_SENHA_PADRAO "avicontrol"
#define MDNS_NOME "avicontrol"
constexpr uint32_t TOKEN_VALIDADE_MS = 12UL * 3600UL * 1000UL;

// ----------------------------------------------------------------------------
// Simulação (apenas quando MODO_SIMULACAO = 1)
// ----------------------------------------------------------------------------
constexpr float SIM_TEMPERATURA_AMBIENTE = 22.0f;
