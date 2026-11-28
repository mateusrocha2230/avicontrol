// =============================================================================
// historico.cpp
// Arquivo /historico.bin de tamanho fixo:
//   cabeçalho (16 bytes) + HISTORICO_CAPACIDADE registros de 8 bytes.
// Os registros ficam também na RAM (~18 KB), assim o servidor web lê da RAM
// e só o laço de controle escreve na flash, em blocos de HISTORICO_BLOCO.
// =============================================================================
#include "historico.h"

#include <Arduino.h>
#include <LittleFS.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "config.h"

namespace historico {

static const char* ARQUIVO = "/historico.bin";
static constexpr uint32_t MAGICO = 0x48495641UL;  // "AVIH"
static constexpr uint16_t VERSAO = 1;

struct __attribute__((packed)) Cabecalho {
  uint32_t magico;
  uint16_t versao;
  uint16_t capacidade;
  uint16_t cabeca;      // próxima posição de escrita
  uint16_t quantidade;
  uint32_t reservado;
};
static_assert(sizeof(Cabecalho) == 16, "Cabecalho deve ter 16 bytes");

static Registro buffer[HISTORICO_CAPACIDADE];
static uint16_t cabeca = 0;
static uint16_t qtd = 0;
static uint32_t total = 0;        // nº de sequência do próximo registro
static uint32_t gravadosAte = 0;  // registros com seq < gravadosAte já estão na flash
static SemaphoreHandle_t mutex = nullptr;

static bool criarArquivoVazio() {
  File f = LittleFS.open(ARQUIVO, "w");
  if (!f) return false;
  Cabecalho h{MAGICO, VERSAO, HISTORICO_CAPACIDADE, 0, 0, 0};
  f.write(reinterpret_cast<const uint8_t*>(&h), sizeof(h));
  uint8_t zeros[256];
  memset(zeros, 0, sizeof(zeros));
  size_t faltam = (size_t)HISTORICO_CAPACIDADE * sizeof(Registro);
  while (faltam > 0) {
    const size_t n = faltam < sizeof(zeros) ? faltam : sizeof(zeros);
    f.write(zeros, n);
    faltam -= n;
  }
  f.close();
  return true;
}

bool iniciar() {
  if (mutex == nullptr) mutex = xSemaphoreCreateMutex();
  cabeca = qtd = 0;
  total = gravadosAte = 0;
  const size_t tamanho = sizeof(Cabecalho) + (size_t)HISTORICO_CAPACIDADE * sizeof(Registro);

  File f = LittleFS.open(ARQUIVO, "r");
  if (f && f.size() == tamanho) {
    Cabecalho h;
    if (f.read(reinterpret_cast<uint8_t*>(&h), sizeof(h)) == sizeof(h) && h.magico == MAGICO &&
        h.versao == VERSAO && h.capacidade == HISTORICO_CAPACIDADE && h.cabeca < HISTORICO_CAPACIDADE &&
        h.quantidade <= HISTORICO_CAPACIDADE) {
      const size_t bytes = (size_t)HISTORICO_CAPACIDADE * sizeof(Registro);
      if (f.read(reinterpret_cast<uint8_t*>(buffer), bytes) == bytes) {
        cabeca = h.cabeca;
        qtd = h.quantidade;
        total = gravadosAte = qtd;
        f.close();
        return true;
      }
    }
  }
  if (f) f.close();
  memset(buffer, 0, sizeof(buffer));
  return criarArquivoVazio();
}

void registrar(const Registro& r) {
  if (mutex == nullptr) return;
  if (xSemaphoreTake(mutex, pdMS_TO_TICKS(50)) != pdTRUE) return;  // não trava o controle
  buffer[cabeca] = r;
  cabeca = (uint16_t)((cabeca + 1) % HISTORICO_CAPACIDADE);
  if (qtd < HISTORICO_CAPACIDADE) qtd++;
  total++;
  const uint32_t pendentes = total - gravadosAte;
  xSemaphoreGive(mutex);
  if (pendentes >= HISTORICO_BLOCO) gravarPendentes();
}

void gravarPendentes() {
  if (mutex == nullptr) return;
  Registro copia[HISTORICO_BLOCO * 4];
  uint16_t posicoes[HISTORICO_BLOCO * 4];
  uint8_t n = 0;
  Cabecalho h{MAGICO, VERSAO, HISTORICO_CAPACIDADE, 0, 0, 0};
  uint32_t ate;

  // Copia rapidamente o que falta gravar e libera a trava antes de usar a flash
  if (xSemaphoreTake(mutex, pdMS_TO_TICKS(50)) != pdTRUE) return;
  ate = total;
  uint32_t inicio = gravadosAte;
  const uint32_t maisAntigo = total - qtd;
  if (inicio < maisAntigo) inicio = maisAntigo;
  if (ate - inicio > sizeof(copia) / sizeof(copia[0])) inicio = ate - sizeof(copia) / sizeof(copia[0]);
  for (uint32_t s = inicio; s < ate; s++) {
    const uint16_t pos = (uint16_t)((cabeca + HISTORICO_CAPACIDADE - (total - s)) % HISTORICO_CAPACIDADE);
    copia[n] = buffer[pos];
    posicoes[n] = pos;
    n++;
  }
  h.cabeca = cabeca;
  h.quantidade = qtd;
  xSemaphoreGive(mutex);

  if (n == 0) return;
  File f = LittleFS.open(ARQUIVO, "r+");
  if (!f) {
    // Arquivo sumiu (ex.: LittleFS regravado): recria e tenta na próxima vez
    criarArquivoVazio();
    return;
  }
  bool ok = true;
  for (uint8_t i = 0; i < n && ok; i++) {
    ok = f.seek(sizeof(Cabecalho) + (uint32_t)posicoes[i] * sizeof(Registro), SeekSet) &&
         f.write(reinterpret_cast<const uint8_t*>(&copia[i]), sizeof(Registro)) == sizeof(Registro);
  }
  if (ok) ok = f.seek(0, SeekSet) && f.write(reinterpret_cast<const uint8_t*>(&h), sizeof(h)) == sizeof(h);
  f.close();
  if (ok) gravadosAte = ate;
}

void intervalo(uint32_t& seqInicio, uint32_t& seqFim) {
  seqInicio = seqFim = 0;
  if (mutex == nullptr || xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) != pdTRUE) return;
  seqInicio = total - qtd;
  seqFim = total;
  xSemaphoreGive(mutex);
}

bool ler(uint32_t seq, Registro& r) {
  if (mutex == nullptr || xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) != pdTRUE) return false;
  bool ok = false;
  if (seq >= total - qtd && seq < total) {
    const uint16_t pos = (uint16_t)((cabeca + HISTORICO_CAPACIDADE - (total - seq)) % HISTORICO_CAPACIDADE);
    r = buffer[pos];
    ok = true;
  }
  xSemaphoreGive(mutex);
  return ok;
}

uint16_t quantidade() { return qtd; }

}  // namespace historico
