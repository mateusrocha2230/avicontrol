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

// Formato antigo (CONFIG_VERSAO 1, firmware 1.0.0): só 3 horários.
// Mantido aqui apenas para converter a configuração já gravada na placa.
struct ConfigControleV1 {
  avi::Fase fase;
  uint8_t semanaFixa;
  int32_t diaAlojamento;
  avi::Horario horarios[3];
  uint16_t transicaoMin;
  bool luz24h;
  float histerese;
  avi::Faixa faixaPoedeira;
};
struct ConfiguracaoV1 {
  uint16_t versao;
  ConfigControleV1 ctrl;
  avi::Modo modo;
  avi::Saida saidaManual;
  float potLampadaQuenteW;
  float potLampadaFriaW;
  char apSenha[64];
  char staSsid[33];
  char staSenha[64];
  char appSenha[33];
};
struct BlocoConfigV1 {
  ConfiguracaoV1 cfg;
  uint32_t crc;
};

static bool converterDaV1(Configuracao& c) {
  BlocoConfigV1 b;
  if (prefs.getBytesLength("cfg") != sizeof(b)) return false;
  if (prefs.getBytes("cfg", &b, sizeof(b)) != sizeof(b)) return false;
  if (b.crc != crc32(reinterpret_cast<const uint8_t*>(&b.cfg), sizeof(b.cfg))) return false;
  if (b.cfg.versao != 1) return false;
  Configuracao n = configuracaoPadrao();  // horários da cria ficam com o padrão
  n.ctrl.fase = b.cfg.ctrl.fase;
  n.ctrl.semanaFixa = b.cfg.ctrl.semanaFixa;
  n.ctrl.diaAlojamento = b.cfg.ctrl.diaAlojamento;
  for (uint8_t i = 0; i < 3; i++) n.ctrl.horarios[i] = b.cfg.ctrl.horarios[i];
  n.ctrl.transicaoMin = b.cfg.ctrl.transicaoMin;
  n.ctrl.luz24h = b.cfg.ctrl.luz24h;
  n.ctrl.histerese = b.cfg.ctrl.histerese;
  n.ctrl.faixaPoedeira = b.cfg.ctrl.faixaPoedeira;
  n.modo = b.cfg.modo;
  n.saidaManual = b.cfg.saidaManual;
  n.potLampadaQuenteW = b.cfg.potLampadaQuenteW;
  n.potLampadaFriaW = b.cfg.potLampadaFriaW;
  memcpy(n.apSenha, b.cfg.apSenha, sizeof(n.apSenha));
  memcpy(n.staSsid, b.cfg.staSsid, sizeof(n.staSsid));
  memcpy(n.staSenha, b.cfg.staSenha, sizeof(n.staSenha));
  memcpy(n.appSenha, b.cfg.appSenha, sizeof(n.appSenha));
  c = n;
  return true;
}

struct BlocoContadores {
  ContadorRele c[NUM_RELES];
  uint32_t crc;
};

bool iniciar() {
  aberto = prefs.begin("avicontrol", false);
  return aberto;
}

static bool salvarBloco(const Configuracao& c);

bool carregarConfig(Configuracao& c) {
  if (!aberto) return false;
  BlocoConfig b;
  if (prefs.getBytesLength("cfg") != sizeof(b)) {
    // Configuração gravada por um firmware anterior? Converte e regrava.
    Configuracao convertida;
    if (!converterDaV1(convertida)) return false;
    if (avi::validarConfig(convertida.ctrl) != nullptr) return false;
    salvarBloco(convertida);
    c = convertida;
    return true;
  }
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

bool salvarConfig(const Configuracao& c) { return salvarBloco(c); }

static bool salvarBloco(const Configuracao& c) {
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
