// =============================================================================
// estado.cpp - configuração padrão e área compartilhada (protegida por mutex)
// =============================================================================
#include "estado.h"

#include <string.h>

#include "config.h"

Configuracao configuracaoPadrao() {
  Configuracao c;
  memset(&c, 0, sizeof(c));
  c.versao = CONFIG_VERSAO;
  c.ctrl = avi::configPadrao();
  c.modo = avi::Modo::AUTOMATICO;
  c.saidaManual = avi::Saida::DESLIGADA;
  c.potLampadaQuenteW = 20.0f;  // halógena G4 12 V 20 W
  c.potLampadaFriaW = 3.0f;     // LED G4 12 V (valor típico; ajuste no aplicativo)
  strncpy(c.apSenha, WIFI_AP_SENHA_PADRAO, sizeof(c.apSenha) - 1);
  strncpy(c.appSenha, APP_SENHA_PADRAO, sizeof(c.appSenha) - 1);
  return c;
}

namespace compartilhado {

static SemaphoreHandle_t mutex = nullptr;
EstadoSistema estado;
Configuracao config;
ComandosPendentes comandos;

void iniciar() {
  if (mutex == nullptr) mutex = xSemaphoreCreateMutex();
  estado = EstadoSistema{};
  memset(&comandos, 0, sizeof(comandos));
  config = configuracaoPadrao();
}

bool travar(uint32_t timeoutMs) {
  if (mutex == nullptr) return false;
  return xSemaphoreTake(mutex, pdMS_TO_TICKS(timeoutMs)) == pdTRUE;
}

void destravar() {
  if (mutex != nullptr) xSemaphoreGive(mutex);
}

}  // namespace compartilhado
