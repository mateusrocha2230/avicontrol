// =============================================================================
// armazenamento.cpp - a configuração inteira é gravada como um bloco com CRC.
// Se o bloco estiver ausente, de outra versão ou corrompido, volta ao padrão.
// =============================================================================
#include "armazenamento.h"

#include <Preferences.h>
#include <string.h>

namespace armazenamento {

static Preferences prefs;
static bool aberto = false;

static uint32_t crc32(const uint8_t* dados, size_t n) {
  uint32_t crc = 0xFFFFFFFFUL;
  for (size_t i = 0; i < n; i++) {
    crc ^= dados[i];
    for (uint8_t b = 0; b < 8; b++) crc = (crc >> 1) ^ (0xEDB88320UL & (0UL - (crc & 1UL)));
  }
  return ~crc;
}

struct BlocoConfig {
  Configuracao cfg;
  uint32_t crc;
};

struct BlocoContadores {
  ContadorRele c[NUM_RELES];
  uint32_t crc;
};

bool iniciar() {
  aberto = prefs.begin("avicontrol", false);
  return aberto;
}

bool carregarConfig(Configuracao& c) {
  if (!aberto) return false;
  BlocoConfig b;
  if (prefs.getBytesLength("cfg") != sizeof(b)) return false;
  if (prefs.getBytes("cfg", &b, sizeof(b)) != sizeof(b)) return false;
  if (b.crc != crc32(reinterpret_cast<const uint8_t*>(&b.cfg), sizeof(b.cfg))) return false;
  if (b.cfg.versao != CONFIG_VERSAO) return false;
  // Garante textos terminados em zero
  b.cfg.apSenha[sizeof(b.cfg.apSenha) - 1] = 0;
  b.cfg.staSsid[sizeof(b.cfg.staSsid) - 1] = 0;
  b.cfg.staSenha[sizeof(b.cfg.staSenha) - 1] = 0;
  b.cfg.appSenha[sizeof(b.cfg.appSenha) - 1] = 0;
  if (avi::validarConfig(b.cfg.ctrl) != nullptr) return false;
  if ((uint8_t)b.cfg.modo > 2 || (uint8_t)b.cfg.saidaManual > 3) return false;
  c = b.cfg;
  return true;
}

bool salvarConfig(const Configuracao& c) {
  if (!aberto) return false;
  BlocoConfig b;
  memset(&b, 0, sizeof(b));
  b.cfg = c;
  b.cfg.versao = CONFIG_VERSAO;
  b.crc = crc32(reinterpret_cast<const uint8_t*>(&b.cfg), sizeof(b.cfg));
  return prefs.putBytes("cfg", &b, sizeof(b)) == sizeof(b);
}

bool carregarContadores(ContadorRele* c, size_t n) {
  if (!aberto || n != NUM_RELES) return false;
  BlocoContadores b;
  if (prefs.getBytesLength("cont") != sizeof(b)) return false;
  if (prefs.getBytes("cont", &b, sizeof(b)) != sizeof(b)) return false;
  if (b.crc != crc32(reinterpret_cast<const uint8_t*>(b.c), sizeof(b.c))) return false;
  memcpy(c, b.c, sizeof(b.c));
  return true;
}

bool salvarContadores(const ContadorRele* c, size_t n) {
  if (!aberto || n != NUM_RELES) return false;
  BlocoContadores b;
  memcpy(b.c, c, sizeof(b.c));
  b.crc = crc32(reinterpret_cast<const uint8_t*>(b.c), sizeof(b.c));
  return prefs.putBytes("cont", &b, sizeof(b)) == sizeof(b);
}

uint8_t carregarUltimaSemana() {
  if (!aberto) return 1;
  const uint8_t s = prefs.getUChar("semana", 1);
  return (s >= 1 && s <= avi::SEMANAS_FRANGO) ? s : 1;
}

void salvarUltimaSemana(uint8_t semana) {
  if (aberto) prefs.putUChar("semana", semana);
}

}  // namespace armazenamento
