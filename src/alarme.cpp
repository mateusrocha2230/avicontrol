// =============================================================================
// alarme.cpp - usa a lógica pura (controle.h) e cuida do buzzer e dos eventos.
// Eventos gravados em /alarmes.bin somente quando um alarme começa ou termina.
// =============================================================================
#include "alarme.h"

#include <Arduino.h>
#include <LittleFS.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "config.h"
#include "saidas.h"

namespace alarme {

static const char* ARQUIVO = "/alarmes.bin";
static constexpr uint32_t MAGICO = 0x4C414941UL;  // "AIAL"

struct __attribute__((packed)) CabecalhoAlarmes {
  uint32_t magico;
  uint8_t cabeca;
  uint8_t quantidade;
  uint16_t reservado;
};

static EventoAlarme eventos[ALARMES_CAPACIDADE];
static uint8_t cabeca = 0;
static uint8_t qtd = 0;
static SemaphoreHandle_t mutex = nullptr;
static avi::EstadoAlarme est;
static uint32_t inicioMs = 0;
static bool sujo = false;
static uint32_t ultimaGravacaoMs = 0;

static void salvar() {
  // Copia sob trava e grava fora dela
  EventoAlarme copia[ALARMES_CAPACIDADE];
  CabecalhoAlarmes h{MAGICO, 0, 0, 0};
  if (xSemaphoreTake(mutex, pdMS_TO_TICKS(50)) != pdTRUE) return;
  memcpy(copia, eventos, sizeof(copia));
  h.cabeca = cabeca;
  h.quantidade = qtd;
  xSemaphoreGive(mutex);

  File f = LittleFS.open(ARQUIVO, "w");
  if (!f) return;
  f.write(reinterpret_cast<const uint8_t*>(&h), sizeof(h));
  f.write(reinterpret_cast<const uint8_t*>(copia), sizeof(copia));
  f.close();
}

void iniciar() {
  if (mutex == nullptr) mutex = xSemaphoreCreateMutex();
  memset(eventos, 0, sizeof(eventos));
  cabeca = qtd = 0;
  File f = LittleFS.open(ARQUIVO, "r");
  if (!f) return;
  CabecalhoAlarmes h;
  bool alterado = false;
  if (f.size() == sizeof(h) + sizeof(eventos) &&
      f.read(reinterpret_cast<uint8_t*>(&h), sizeof(h)) == sizeof(h) && h.magico == MAGICO &&
      h.cabeca < ALARMES_CAPACIDADE && h.quantidade <= ALARMES_CAPACIDADE &&
      f.read(reinterpret_cast<uint8_t*>(eventos), sizeof(eventos)) == sizeof(eventos)) {
    cabeca = h.cabeca;
    qtd = h.quantidade;
    // Alarme que estava em curso quando a energia caiu
    for (uint8_t i = 0; i < ALARMES_CAPACIDADE; i++) {
      if (eventos[i].tipo != 0 && eventos[i].fim == ALARME_FIM_EM_CURSO) {
        eventos[i].fim = ALARME_FIM_INTERROMPIDO;
        alterado = true;
      }
    }
  } else {
    memset(eventos, 0, sizeof(eventos));
  }
  f.close();
  if (alterado) salvar();
}

static void abrirEvento(avi::TipoAlarme tipo, uint32_t epoch) {
  if (xSemaphoreTake(mutex, pdMS_TO_TICKS(50)) != pdTRUE) return;
  EventoAlarme& e = eventos[cabeca];
  e.inicio = epoch;
  e.fim = ALARME_FIM_EM_CURSO;
  e.tipo = (uint8_t)tipo;
  cabeca = (uint8_t)((cabeca + 1) % ALARMES_CAPACIDADE);
  if (qtd < ALARMES_CAPACIDADE) qtd++;
  xSemaphoreGive(mutex);
}

static void fecharEvento(uint32_t epoch) {
  if (xSemaphoreTake(mutex, pdMS_TO_TICKS(50)) != pdTRUE) return;
  if (qtd > 0) {
    EventoAlarme& e = eventos[(cabeca + ALARMES_CAPACIDADE - 1) % ALARMES_CAPACIDADE];
    if (e.fim == ALARME_FIM_EM_CURSO) e.fim = (epoch != 0) ? epoch : 1;  // 1 = fim sem hora
  }
  xSemaphoreGive(mutex);
}

void atualizar(bool tempValida, float temp, avi::Faixa f, uint32_t epochLocal, uint32_t agoraMs) {
  const avi::TipoAlarme antes = est.tipo;
  avi::atualizarAlarme(est, tempValida, temp, f);
  if (est.tipo == antes) return;
  if (antes != avi::TipoAlarme::NENHUM) fecharEvento(epochLocal);
  if (est.tipo != avi::TipoAlarme::NENHUM) {
    abrirEvento(est.tipo, epochLocal);
    if (antes == avi::TipoAlarme::NENHUM) inicioMs = agoraMs;  // bipe começa já
  }
  sujo = true;  // gravado por periodico(), no máximo 1 vez por minuto
}

void periodico(uint32_t agoraMs, bool forcar) {
  if (!sujo) return;
  if (!forcar && (agoraMs - ultimaGravacaoMs) < 60000UL) return;
  sujo = false;
  ultimaGravacaoMs = agoraMs;
  salvar();
}

bool silenciar() { return avi::silenciarAlarme(est); }

const avi::EstadoAlarme& estado() { return est; }

void atualizarBuzzer(uint32_t agoraMs) { saidas::buzzer(avi::buzzerDeveTocar(est, agoraMs - inicioMs)); }

size_t copiarEventos(EventoAlarme* destino, size_t max) {
  if (mutex == nullptr || xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) != pdTRUE) return 0;
  size_t n = 0;
  for (uint8_t i = 0; i < qtd && n < max; i++) {
    destino[n++] = eventos[(cabeca + ALARMES_CAPACIDADE - 1 - i) % ALARMES_CAPACIDADE];
  }
  xSemaphoreGive(mutex);
  return n;
}

}  // namespace alarme
