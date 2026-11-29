// =============================================================================
// api.cpp - endpoints do AviControl (usados pelo Wi-Fi e pelo Bluetooth)
//
// Nada aqui mexe no hardware: lê a cópia do estado publicada pelo laço de
// controle (com trava de tempo limitado) e deixa comandos pendentes.
// =============================================================================
#include "api.h"

#include <ArduinoJson.h>
#include <LittleFS.h>
#include <WiFi.h>
#include <esp_system.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "alarme.h"
#include "ble.h"
#include "config.h"
#include "controle.h"
#include "estado.h"
#include "historico.h"

using namespace avi;

// ----------------------------------------------------------------------------
// FonteEmPedacos
// ----------------------------------------------------------------------------
size_t FonteEmPedacos::preencher(uint8_t* buf, size_t max) {
  size_t n = 0;
  while (n < max) {
    if (pos_ >= resto_.length()) {
      if (fim_) break;
      resto_ = "";
      pos_ = 0;
      if (!proxima(resto_)) fim_ = true;
      continue;
    }
    size_t k = resto_.length() - pos_;
    if (k > max - n) k = max - n;
    memcpy(buf + n, resto_.c_str() + pos_, k);
    n += k;
    pos_ += k;
  }
  return n;
}

namespace api {

static SemaphoreHandle_t mutexApi = nullptr;  // HTTP e BLE rodam em tarefas diferentes

// ----------------------------------------------------------------------------
// Sessões (login simples por senha)
// ----------------------------------------------------------------------------
static constexpr uint8_t MAX_SESSOES = 4;
struct Sessao {
  char token[33];
  uint32_t ultimoUsoMs;
};
static Sessao sessoes[MAX_SESSOES];
static uint8_t falhasLogin = 0;
static uint32_t bloqueioAteMs = 0;

// ----------------------------------------------------------------------------
// Utilitários
// ----------------------------------------------------------------------------
static bool iguaisTempoConstante(const char* a, const char* b) {
  const size_t na = strlen(a), nb = strlen(b);
  uint8_t dif = (na == nb) ? 0 : 1;
  for (size_t i = 0; i < na && i < nb; i++) dif |= (uint8_t)(a[i] ^ b[i]);
  return dif == 0;
}

static void json(RespostaApi& r, int codigo, const JsonDocument& doc) {
  r.codigo = codigo;
  r.corpo = "";
  serializeJson(doc, r.corpo);
}

static void erro(RespostaApi& r, int codigo, const char* msg) {
  JsonDocument d;
  d["ok"] = false;
  d["erro"] = msg;
  json(r, codigo, d);
}

static void ok(RespostaApi& r, const char* msg = nullptr) {
  JsonDocument d;
  d["ok"] = true;
  if (msg != nullptr) d["mensagem"] = msg;
  json(r, 200, d);
}

// Número com 1 casa decimal (evita "27.39999962" no JSON)
static auto num1(float v) -> decltype(serialized(String())) { return serialized(String(v, 1)); }

// "28.0" -> "28,0" (texto exibido ao usuário)
static String decimalBr(float v) {
  String s(v, 1);
  s.replace(".", ",");
  return s;
}

static void horaTexto(uint32_t epoch, char* destino, size_t n) {
  const uint32_t s = epoch % 86400UL;
  snprintf(destino, n, "%02u:%02u:%02u", (unsigned)(s / 3600), (unsigned)((s / 60) % 60), (unsigned)(s % 60));
}

static void dataTexto(uint32_t epoch, char* destino, size_t n) {
  int a;
  unsigned m, d;
  dataDeDias(diaDoEpoch(epoch), a, m, d);
  snprintf(destino, n, "%02u/%02u/%04d", d, m, a);
}

static bool lerCorpoJson(const RequisicaoApi& q, RespostaApi& r, JsonDocument& doc) {
  if (q.corpo == nullptr) {
    erro(r, 400, "Corpo da requisição ausente ou maior que 2 KB.");
    return false;
  }
  const DeserializationError e = deserializeJson(doc, q.corpo);
  if (e || !doc.is<JsonObject>()) {
    erro(r, 400, "JSON inválido.");
    return false;
  }
  return true;
}

static bool autorizado(const RequisicaoApi& q) {
  if (q.token.length() != 32) return false;
  const uint32_t agora = millis();
  for (Sessao& s : sessoes) {
    if (s.token[0] == 0) continue;
    if (agora - s.ultimoUsoMs > TOKEN_VALIDADE_MS) {
      s.token[0] = 0;
      continue;
    }
    if (iguaisTempoConstante(q.token.c_str(), s.token)) {
      s.ultimoUsoMs = agora;
      return true;
    }
  }
  return false;
}

static bool exigirLogin(const RequisicaoApi& q, RespostaApi& r) {
  if (autorizado(q)) return true;
  erro(r, 401, "Faça login para alterar o equipamento.");
  return false;
}

static bool copiarEstado(EstadoSistema& e, Configuracao& c) {
  Trava t(100);
  if (!t.ok()) return false;
  e = compartilhado::estado;
  c = compartilhado::config;
  return true;
}

static void ocupado(RespostaApi& r) { erro(r, 503, "Controlador ocupado, tente de novo."); }

// ----------------------------------------------------------------------------
// Texto do motivo da saída (ex.: "aquecendo até 28,0 °C")
// ----------------------------------------------------------------------------
static String textoMotivo(const EstadoSistema& e, const Configuracao& c) {
  String s;
  switch (e.motivo) {
    case Motivo::MANUAL: s = "escolha manual"; break;
    case Motivo::MONITORAMENTO: s = "monitoramento: lâmpadas apagadas"; break;
    case Motivo::HORARIO_TRANSICAO: s = "programa de luz: transição (início/fim do período)"; break;
    case Motivo::HORARIO: s = "programa de luz: dentro do horário"; break;
    case Motivo::ESCURO: s = "programa de luz: período escuro"; break;
    case Motivo::FORA_HORARIO_24H: s = "fora do horário: luz 24 h mantém a QUENTE"; break;
    case Motivo::AQUECENDO:
      s = "aquecendo até " + decimalBr(alvoAquecimento(e.faixa, c.ctrl.histerese)) + " °C";
      break;
    case Motivo::ESFRIANDO:
      s = "esfriando até " + decimalBr(alvoResfriamento(e.faixa, c.ctrl.histerese)) + " °C";
      break;
    case Motivo::SEM_SENSOR: s = "sem leitura de temperatura: segue o horário"; break;
    case Motivo::SEM_HORA: s = "relógio sem hora: controle só pela temperatura"; break;
  }
  if (e.saidaAtual != e.saidaDesejada) {
    s += " (aguardando proteção do relé: ";
    s += nomeSaida(e.saidaDesejada);
    s += ")";
  }
  return s;
}

static const char* codigoMotivo(Motivo m) {
  switch (m) {
    case Motivo::MANUAL: return "MANUAL";
    case Motivo::MONITORAMENTO: return "MONITORAMENTO";
    case Motivo::HORARIO_TRANSICAO: return "HORARIO_TRANSICAO";
    case Motivo::HORARIO: return "HORARIO";
    case Motivo::ESCURO: return "ESCURO";
    case Motivo::FORA_HORARIO_24H: return "FORA_HORARIO_24H";
    case Motivo::AQUECENDO: return "AQUECENDO";
    case Motivo::ESFRIANDO: return "ESFRIANDO";
    case Motivo::SEM_SENSOR: return "SEM_SENSOR";
    case Motivo::SEM_HORA: return "SEM_HORA";
  }
  return "?";
}

// ----------------------------------------------------------------------------
// GET /api/estado
// ----------------------------------------------------------------------------
static void apiEstado(const RequisicaoApi&, RespostaApi& r) {
  EstadoSistema e;
  Configuracao c;
  if (!copiarEstado(e, c)) return ocupado(r);
  JsonDocument d;
  char buf[24];
  d["versao"] = FIRMWARE_VERSAO;
  d["simulacao"] = e.simulacao;
  d["horaValida"] = e.horaValida;
  d["epoch"] = e.epochLocal;
  if (e.horaValida) {
    horaTexto(e.epochLocal, buf, sizeof(buf));
    d["hora"] = buf;
    dataTexto(e.epochLocal, buf, sizeof(buf));
    d["data"] = buf;
  } else {
    d["hora"] = "--:--:--";
    d["data"] = "--/--/----";
  }
  if (e.temp.valida) {
    d["temperatura"] = num1(e.temp.valor);
  } else {
    d["temperatura"] = nullptr;
  }
  d["fonte"] = nomeFonte(e.temp.fonte);
  d["sensorReserva"] = e.temp.valida && e.temp.fonte == FonteTemp::DHT22;
  if (e.umidValida) {
    d["umidade"] = (int)lroundf(e.umidade);
  } else {
    d["umidade"] = nullptr;
  }
  d["faixa"]["min"] = num1(e.faixa.min);
  d["faixa"]["max"] = num1(e.faixa.max);
  if (!e.temp.valida) {
    d["situacao"] = "sem leitura";
  } else if (e.temp.valor < e.faixa.min) {
    d["situacao"] = "abaixo";
  } else if (e.temp.valor > e.faixa.max) {
    d["situacao"] = "acima";
  } else {
    d["situacao"] = "dentro";
  }
  d["modo"] = nomeModo(c.modo);
  d["saida"] = nomeSaida(e.saidaAtual);
  d["saidaDesejada"] = nomeSaida(e.saidaDesejada);
  d["saidaManual"] = nomeSaida(c.saidaManual);
  d["motivo"] = textoMotivo(e, c);
  d["motivoCodigo"] = codigoMotivo(e.motivo);  // o aplicativo monta a frase simples
  if (e.motivo == Motivo::AQUECENDO) {
    d["alvo"] = num1(alvoAquecimento(e.faixa, c.ctrl.histerese));
  } else if (e.motivo == Motivo::ESFRIANDO) {
    d["alvo"] = num1(alvoResfriamento(e.faixa, c.ctrl.histerese));
  } else {
    d["alvo"] = nullptr;
  }
  d["aguardandoRele"] = e.saidaAtual != e.saidaDesejada;
  d["estadoTermico"] = nomeEstadoTermico(e.estadoTermico);
  d["fase"] = nomeFase(c.ctrl.fase);
  d["semana"] = e.semana;
  d["semanaFixa"] = c.ctrl.semanaFixa;
  d["luz24h"] = c.ctrl.luz24h;
  formatarHora(e.horario.liga, buf);
  d["horario"]["liga"] = buf;
  formatarHora(e.horario.desliga, buf);
  d["horario"]["desliga"] = buf;
  JsonObject al = d["alarme"].to<JsonObject>();
  al["ativo"] = alarmeAtivo(e.alarme);
  al["tipo"] = !alarmeAtivo(e.alarme) ? "NENHUM" : (e.alarme.tipo == TipoAlarme::SENSOR ? "SENSOR" : "TEMPERATURA");
  al["detalhe"] = nomeAlarme(e.alarme.tipo);
  al["silenciado"] = e.alarme.silenciado;
  d["reserva"] = e.reservaLigada;
  d["reservaDesejada"] = e.reservaDesejada;
  d["uptime"] = e.uptimeS;
  d["dispositivo"] = ble::nome();
  json(r, 200, d);
}

// ----------------------------------------------------------------------------
// POST /api/login {senha}   |   POST /api/logout
// ----------------------------------------------------------------------------
static void apiLogin(const RequisicaoApi& q, RespostaApi& r) {
  const uint32_t agora = millis();
  if ((int32_t)(bloqueioAteMs - agora) > 0) return erro(r, 429, "Muitas tentativas. Aguarde 1 minuto.");
  JsonDocument doc;
  if (!lerCorpoJson(q, r, doc)) return;
  const char* senha = doc["senha"] | "";
  EstadoSistema e;
  Configuracao c;
  if (!copiarEstado(e, c)) return ocupado(r);
  if (!iguaisTempoConstante(senha, c.appSenha)) {
    if (++falhasLogin >= 5) {
      falhasLogin = 0;
      bloqueioAteMs = agora + 60000UL;
    }
    return erro(r, 403, "Senha incorreta.");
  }
  falhasLogin = 0;
  uint8_t alvo = 0;  // sessão livre ou a mais antiga
  for (uint8_t i = 0; i < MAX_SESSOES; i++) {
    if (sessoes[i].token[0] == 0) {
      alvo = i;
      break;
    }
    if (sessoes[i].ultimoUsoMs < sessoes[alvo].ultimoUsoMs) alvo = i;
  }
  for (uint8_t i = 0; i < 16; i++) {
    snprintf(&sessoes[alvo].token[i * 2], 3, "%02x", (unsigned)(esp_random() & 0xFF));
  }
  sessoes[alvo].ultimoUsoMs = agora;
  JsonDocument d;
  d["ok"] = true;
  d["token"] = sessoes[alvo].token;
  json(r, 200, d);
}

static void apiLogout(const RequisicaoApi& q, RespostaApi& r) {
  if (q.token.length() == 32) {
    for (Sessao& s : sessoes) {
      if (s.token[0] != 0 && iguaisTempoConstante(q.token.c_str(), s.token)) s.token[0] = 0;
    }
  }
  ok(r);
}

// ----------------------------------------------------------------------------
// POST /api/controle {modo, saida, silenciar, reserva, apagarTudo}
// ----------------------------------------------------------------------------
static void apiControle(const RequisicaoApi& q, RespostaApi& r) {
  if (!exigirLogin(q, r)) return;
  JsonDocument doc;
  if (!lerCorpoJson(q, r, doc)) return;

  ComandosPendentes novo;
  memset(&novo, 0, sizeof(novo));
  bool algum = false;

  if (!doc["modo"].isNull()) {
    if (!modoDeTexto(doc["modo"].as<const char*>(), novo.modo)) return erro(r, 400, "modo deve ser AUTOMATICO, MANUAL ou MONITORAMENTO.");
    novo.temModo = algum = true;
  }
  if (!doc["saida"].isNull()) {
    if (!saidaDeTexto(doc["saida"].as<const char*>(), novo.saida)) return erro(r, 400, "saida deve ser DESLIGADA, QUENTE, FRIA ou QUENTE+FRIA.");
    novo.temSaida = algum = true;
  }
  if (!doc["silenciar"].isNull()) {
    if (!doc["silenciar"].is<bool>()) return erro(r, 400, "silenciar deve ser true ou false.");
    novo.silenciar = doc["silenciar"].as<bool>();
    algum = algum || novo.silenciar;
  }
  if (!doc["reserva"].isNull()) {
    if (!doc["reserva"].is<bool>()) return erro(r, 400, "reserva deve ser true ou false.");
    novo.temReserva = algum = true;
    novo.reserva = doc["reserva"].as<bool>();
  }
  if (doc["apagarTudo"].is<bool>() && doc["apagarTudo"].as<bool>()) {
    novo.temModo = true;  // "Apagar tudo": MONITORAMENTO e relé reserva desligado
    novo.modo = Modo::MONITORAMENTO;
    novo.temReserva = true;
    novo.reserva = false;
    algum = true;
  }
  if (!algum) return erro(r, 400, "Nenhum comando reconhecido.");

  Trava t(100);
  if (!t.ok()) return ocupado(r);
  ComandosPendentes& c = compartilhado::comandos;
  if (novo.temModo) {
    c.temModo = true;
    c.modo = novo.modo;
  }
  if (novo.temSaida) {
    c.temSaida = true;
    c.saida = novo.saida;
  }
  if (novo.silenciar) c.silenciar = true;
  if (novo.temReserva) {
    c.temReserva = true;
    c.reserva = novo.reserva;
  }
  ok(r, "Comando enviado ao controlador.");
}

// ----------------------------------------------------------------------------
// GET /api/config
// ----------------------------------------------------------------------------
static void horarioJson(JsonObject o, const Horario& h) {
  char b[6];
  formatarHora(h.liga, b);
  o["liga"] = b;
  formatarHora(h.desliga, b);
  o["desliga"] = b;
}

static void apiConfigGet(const RequisicaoApi&, RespostaApi& r) {
  EstadoSistema e;
  Configuracao c;
  if (!copiarEstado(e, c)) return ocupado(r);
  JsonDocument d;
  char b[11];
  d["fase"] = nomeFase(c.ctrl.fase);
  if (c.ctrl.diaAlojamento != 0) {
    formatarDataIso(c.ctrl.diaAlojamento, b);
    d["dataAlojamento"] = b;
  } else {
    d["dataAlojamento"] = "";
  }
  d["semanaFixa"] = c.ctrl.semanaFixa;
  d["semanaAtual"] = e.semana;
  horarioJson(d["horarios"]["frangoSemana1"].to<JsonObject>(), c.ctrl.horarios[HOR_FRANGO_SEM1]);
  horarioJson(d["horarios"]["frangoSemana2a6"].to<JsonObject>(), c.ctrl.horarios[HOR_FRANGO_SEM2_6]);
  horarioJson(d["horarios"]["poedeira"].to<JsonObject>(), c.ctrl.horarios[HOR_POEDEIRA]);
  horarioJson(d["horarios"]["criaSemana1"].to<JsonObject>(), c.ctrl.horarios[HOR_CRIA_SEM1]);
  horarioJson(d["horarios"]["criaSemana2a6"].to<JsonObject>(), c.ctrl.horarios[HOR_CRIA_SEM2_6]);
  d["transicaoMin"] = c.ctrl.transicaoMin;
  d["luz24h"] = c.ctrl.luz24h;
  d["histerese"] = num1(c.ctrl.histerese);
  d["poedeira"]["min"] = num1(c.ctrl.faixaPoedeira.min);
  d["poedeira"]["max"] = num1(c.ctrl.faixaPoedeira.max);
  d["potencia"]["quente"] = num1(c.potLampadaQuenteW);
  d["potencia"]["fria"] = num1(c.potLampadaFriaW);
  d["lampadasPorCircuito"] = LAMPADAS_POR_CIRCUITO;
  d["wifi"]["apSsid"] = WIFI_AP_SSID;
  d["wifi"]["staSsid"] = c.staSsid;
  d["wifi"]["staSenhaDefinida"] = c.staSenha[0] != 0;
  json(r, 200, d);  // as senhas nunca são devolvidas
}

// ----------------------------------------------------------------------------
// POST /api/config  (atualização parcial)
// ----------------------------------------------------------------------------
static const char* lerHorario(JsonVariantConst v, Horario& h) {
  if (v.isNull()) return nullptr;
  if (!v.is<JsonObjectConst>()) return "Horário deve ser {\"liga\":\"HH:MM\",\"desliga\":\"HH:MM\"}.";
  Horario n = h;
  if (!v["liga"].isNull() && !horaDeTexto(v["liga"].as<const char*>(), n.liga)) return "Hora de ligar inválida (use HH:MM).";
  if (!v["desliga"].isNull() && !horaDeTexto(v["desliga"].as<const char*>(), n.desliga)) return "Hora de desligar inválida (use HH:MM).";
  h = n;
  return nullptr;
}

static const char* lerNumero(JsonVariantConst v, float& destino, const char* msg) {
  if (v.isNull()) return nullptr;
  if (!v.is<float>()) return msg;
  destino = v.as<float>();
  return nullptr;
}

static const char* lerTexto(JsonVariantConst v, char* destino, size_t tamanho, const char* msg) {
  if (v.isNull()) return nullptr;
  if (!v.is<const char*>()) return msg;
  const char* s = v.as<const char*>();
  if (strlen(s) >= tamanho) return msg;
  strncpy(destino, s, tamanho - 1);
  destino[tamanho - 1] = 0;
  return nullptr;
}

static const char* aplicarConfig(const JsonDocument& doc, Configuracao& c, bool& precisaReiniciar) {
  const char* e = nullptr;
  ConfigControle& k = c.ctrl;

  if (!doc["fase"].isNull() && !faseDeTexto(doc["fase"].as<const char*>(), k.fase)) return "fase deve ser FRANGO, CRIA ou POEDEIRA.";
  if (!doc["dataAlojamento"].isNull()) {
    int32_t dias;
    if (!lerDataIso(doc["dataAlojamento"].as<const char*>(), dias)) return "dataAlojamento inválida (use AAAA-MM-DD).";
    k.diaAlojamento = dias;
  }
  if (!doc["semanaFixa"].isNull()) {
    if (!doc["semanaFixa"].is<int>()) return "semanaFixa deve ser um número de 0 a 6.";
    const int s = doc["semanaFixa"].as<int>();
    if (s < 0 || s > SEMANAS_FRANGO) return "semanaFixa deve ser 0 (automática) ou de 1 a 6.";
    k.semanaFixa = (uint8_t)s;
  }
  JsonVariantConst hs = doc["horarios"];
  if (!hs.isNull()) {
    if ((e = lerHorario(hs["frangoSemana1"], k.horarios[HOR_FRANGO_SEM1])) != nullptr) return e;
    if ((e = lerHorario(hs["frangoSemana2a6"], k.horarios[HOR_FRANGO_SEM2_6])) != nullptr) return e;
    if ((e = lerHorario(hs["poedeira"], k.horarios[HOR_POEDEIRA])) != nullptr) return e;
    if ((e = lerHorario(hs["criaSemana1"], k.horarios[HOR_CRIA_SEM1])) != nullptr) return e;
    if ((e = lerHorario(hs["criaSemana2a6"], k.horarios[HOR_CRIA_SEM2_6])) != nullptr) return e;
  }
  if (!doc["transicaoMin"].isNull()) {
    if (!doc["transicaoMin"].is<int>()) return "transicaoMin deve ser um número inteiro de minutos.";
    const int t = doc["transicaoMin"].as<int>();
    if (t < 0 || t > 180) return "Transição deve ficar entre 0 e 180 minutos.";
    k.transicaoMin = (uint16_t)t;
  }
  if (!doc["luz24h"].isNull()) {
    if (!doc["luz24h"].is<bool>()) return "luz24h deve ser true ou false.";
    k.luz24h = doc["luz24h"].as<bool>();
  }
  if ((e = lerNumero(doc["histerese"], k.histerese, "histerese deve ser um número.")) != nullptr) return e;
  if ((e = lerNumero(doc["poedeira"]["min"], k.faixaPoedeira.min, "Limite baixo da poedeira deve ser um número.")) != nullptr) return e;
  if ((e = lerNumero(doc["poedeira"]["max"], k.faixaPoedeira.max, "Limite alto da poedeira deve ser um número.")) != nullptr) return e;
  if ((e = lerNumero(doc["potencia"]["quente"], c.potLampadaQuenteW, "Potência da halógena deve ser um número.")) != nullptr) return e;
  if ((e = lerNumero(doc["potencia"]["fria"], c.potLampadaFriaW, "Potência do LED deve ser um número.")) != nullptr) return e;

  const Configuracao antes = c;
  if ((e = lerTexto(doc["senhaApp"], c.appSenha, sizeof(c.appSenha), "Senha do aplicativo muito longa.")) != nullptr) return e;
  if ((e = lerTexto(doc["wifi"]["apSenha"], c.apSenha, sizeof(c.apSenha), "Senha do Wi-Fi muito longa.")) != nullptr) return e;
  if ((e = lerTexto(doc["wifi"]["staSsid"], c.staSsid, sizeof(c.staSsid), "Nome da rede muito longo.")) != nullptr) return e;
  if ((e = lerTexto(doc["wifi"]["staSenha"], c.staSenha, sizeof(c.staSenha), "Senha da rede muito longa.")) != nullptr) return e;

  // Validação completa (no ESP32, não só no aplicativo)
  if ((e = validarConfig(k)) != nullptr) return e;
  if ((e = validarPotencia(c.potLampadaQuenteW)) != nullptr) return e;
  if ((e = validarPotencia(c.potLampadaFriaW)) != nullptr) return e;
  if ((e = validarSenhaApp(c.appSenha)) != nullptr) return e;
  if ((e = validarSenhaAp(c.apSenha)) != nullptr) return e;
  if ((e = validarSsid(c.staSsid)) != nullptr) return e;
  if ((e = validarSenhaSta(c.staSenha)) != nullptr) return e;

  precisaReiniciar = strcmp(antes.apSenha, c.apSenha) != 0 || strcmp(antes.staSsid, c.staSsid) != 0 ||
                     strcmp(antes.staSenha, c.staSenha) != 0;
  return nullptr;
}

static void apiConfigPost(const RequisicaoApi& q, RespostaApi& r) {
  if (!exigirLogin(q, r)) return;
  JsonDocument doc;
  if (!lerCorpoJson(q, r, doc)) return;
  Configuracao c;
  {
    Trava t(100);
    if (!t.ok()) return ocupado(r);
    c = compartilhado::comandos.temConfig ? compartilhado::comandos.config : compartilhado::config;
  }
  bool reiniciar = false;
  const char* e = aplicarConfig(doc, c, reiniciar);
  if (e != nullptr) return erro(r, 400, e);
  {
    Trava t(100);
    if (!t.ok()) return ocupado(r);
    compartilhado::comandos.config = c;
    compartilhado::comandos.temConfig = true;
  }
  JsonDocument d;
  d["ok"] = true;
  d["reiniciarNecessario"] = reiniciar;
  d["mensagem"] = reiniciar ? "Configuração salva. Reinicie o equipamento para aplicar o Wi-Fi." : "Configuração salva.";
  json(r, 200, d);
}

// ----------------------------------------------------------------------------
// POST /api/rtc {epoch, fuso}   |   POST /api/reiniciar
// ----------------------------------------------------------------------------
static void apiRtc(const RequisicaoApi& q, RespostaApi& r) {
  if (!exigirLogin(q, r)) return;
  JsonDocument doc;
  if (!lerCorpoJson(q, r, doc)) return;
  if (!doc["epoch"].is<double>()) return erro(r, 400, "epoch (segundos) é obrigatório.");
  const double epoch = doc["epoch"].as<double>();
  const int fuso = doc["fuso"] | 0;
  if (fuso < -720 || fuso > 840) return erro(r, 400, "fuso deve ficar entre -720 e 840 minutos.");
  const double local = epoch + (double)fuso * 60.0;
  if (local < 1704067200.0 || local > 4102444799.0) return erro(r, 400, "Data/hora fora do intervalo 2024-2099.");
  Trava t(100);
  if (!t.ok()) return ocupado(r);
  compartilhado::comandos.temRtc = true;
  compartilhado::comandos.rtcEpochLocal = (uint32_t)local;
  ok(r, "Relógio acertado.");
}

static void apiReiniciar(const RequisicaoApi& q, RespostaApi& r) {
  if (!exigirLogin(q, r)) return;
  Trava t(100);
  if (!t.ok()) return ocupado(r);
  compartilhado::comandos.reiniciar = true;
  ok(r, "Reiniciando em instantes...");
}

// ----------------------------------------------------------------------------
// Histórico (JSON e CSV) em pedaços
// ----------------------------------------------------------------------------
class FonteHistorico : public FonteEmPedacos {
 public:
  FonteHistorico(bool csv, uint32_t desde, uint32_t passo, const String& cabecalho, const String& rodape)
      : csv_(csv), desde_(desde), passo_(passo), cabecalho_(cabecalho), rodape_(rodape) {
    historico::intervalo(seq_, fim_);
  }

  bool proxima(String& linha) override {
    if (!cabecalhoEnviado_) {
      cabecalhoEnviado_ = true;
      linha = cabecalho_;
      return true;
    }
    Registro reg;
    while (seq_ < fim_) {
      const uint32_t s = seq_++;
      if (!historico::ler(s, reg)) continue;
      if (reg.epoch < desde_) continue;
      if (passo_ > INTERVALO_HISTORICO_S) {
        const uint32_t balde = reg.epoch / passo_;
        if (balde == ultimoBalde_) continue;
        ultimoBalde_ = balde;
      }
      formatar(reg, linha);
      return true;
    }
    linha = rodape_;
    return false;
  }

 private:
  void formatar(const Registro& g, String& linha) {
    char b[120];
    if (csv_) {
      int a;
      unsigned m, d;
      dataDeDias(diaDoEpoch(g.epoch), a, m, d);
      const uint32_t s = g.epoch % 86400UL;
      char temp[12] = "";
      if (g.temp10 != HIST_TEMP_INVALIDA) {
        snprintf(temp, sizeof(temp), "%d,%d", g.temp10 / 10, abs(g.temp10 % 10));  // vírgula decimal
        if (g.temp10 < 0 && g.temp10 > -10) snprintf(temp, sizeof(temp), "-0,%d", abs(g.temp10 % 10));
      }
      char umid[6] = "";
      if (g.umid != HIST_UMID_INVALIDA) snprintf(umid, sizeof(umid), "%u", (unsigned)g.umid);
      snprintf(b, sizeof(b), "%02u/%02u/%04d %02u:%02u;%s;%s;%s;%s;%s;%s;%s\r\n", d, m, a, (unsigned)(s / 3600),
               (unsigned)((s / 60) % 60), temp, umid, nomeSaida((Saida)(g.flags & HF_SAIDA_MASCARA)),
               nomeModo((Modo)((g.flags >> HF_MODO_DESLOC) & 0x03)), (g.flags & HF_ALARME) ? "sim" : "nao",
               (g.flags & HF_SENSOR_RESERVA) ? "sim" : "nao", (g.flags & HF_RELE_RESERVA) ? "sim" : "nao");
    } else {
      char temp[8] = "null";
      if (g.temp10 != HIST_TEMP_INVALIDA) snprintf(temp, sizeof(temp), "%d", g.temp10);
      char umid[6] = "null";
      if (g.umid != HIST_UMID_INVALIDA) snprintf(umid, sizeof(umid), "%u", (unsigned)g.umid);
      snprintf(b, sizeof(b), "%s[%lu,%s,%s,%u]", primeiro_ ? "" : ",", (unsigned long)g.epoch, temp, umid,
               (unsigned)g.flags);
      primeiro_ = false;
    }
    linha = b;
  }

  bool csv_;
  uint32_t desde_;
  uint32_t passo_;
  String cabecalho_;
  String rodape_;
  uint32_t seq_ = 0;
  uint32_t fim_ = 0;
  uint32_t ultimoBalde_ = 0xFFFFFFFFUL;
  bool cabecalhoEnviado_ = false;
  bool primeiro_ = true;
};

static void apiHistorico(const RequisicaoApi& q, RespostaApi& r) {
  EstadoSistema e;
  Configuracao c;
  if (!copiarEstado(e, c)) return ocupado(r);
  const String periodo = q.periodo.length() ? q.periodo : String("24h");
  if (periodo != "24h" && periodo != "7d") return erro(r, 400, "periodo deve ser 24h ou 7d.");
  const bool semana = (periodo == "7d");
  const uint32_t janela = semana ? 7UL * 86400UL : 86400UL;
  const uint32_t passo = semana ? 900UL : INTERVALO_HISTORICO_S;  // 7 dias: 1 ponto a cada 15 min
  const uint32_t agora = e.horaValida ? e.epochLocal : 0;
  const uint32_t desde = (agora > janela) ? agora - janela : 0;
  String cab = "{\"periodo\":\"" + periodo + "\",\"passo\":" + String(passo) + ",\"agora\":" + String(agora) +
               ",\"horaValida\":" + (e.horaValida ? "true" : "false") +
               ",\"potQuenteW\":" + String(c.potLampadaQuenteW * LAMPADAS_POR_CIRCUITO, 1) +
               ",\"potFriaW\":" + String(c.potLampadaFriaW * LAMPADAS_POR_CIRCUITO, 1) + ",\"pontos\":[";
  r.codigo = 200;
  r.fonte = std::make_shared<FonteHistorico>(false, desde, passo, cab, String("]}"));
}

static void apiHistoricoCsv(const RequisicaoApi&, RespostaApi& r) {
  const String cab = "data_hora;temperatura_C;umidade_pct;saida;modo;alarme;sensor_reserva;rele_reserva\r\n";
  r.codigo = 200;
  r.tipo = "text/csv; charset=utf-8";
  r.nomeArquivo = "avicontrol_historico.csv";
  r.fonte = std::make_shared<FonteHistorico>(true, 0, INTERVALO_HISTORICO_S, cab, String(""));
}

// ----------------------------------------------------------------------------
// GET /api/alarmes
// ----------------------------------------------------------------------------
static void apiAlarmes(const RequisicaoApi&, RespostaApi& r) {
  EstadoSistema e;
  Configuracao c;
  if (!copiarEstado(e, c)) return ocupado(r);
  std::unique_ptr<EventoAlarme[]> ev(new EventoAlarme[ALARMES_CAPACIDADE]);
  const size_t n = alarme::copiarEventos(ev.get(), ALARMES_CAPACIDADE);
  JsonDocument d;
  d["agora"] = e.horaValida ? e.epochLocal : 0;
  JsonArray lista = d["alarmes"].to<JsonArray>();
  for (size_t i = 0; i < n; i++) {
    JsonObject o = lista.add<JsonObject>();
    const TipoAlarme tipo = (TipoAlarme)ev[i].tipo;
    o["tipo"] = (tipo == TipoAlarme::SENSOR) ? "SENSOR" : "TEMPERATURA";
    o["detalhe"] = nomeAlarme(tipo);
    o["inicio"] = ev[i].inicio;
    const bool emCurso = ev[i].fim == ALARME_FIM_EM_CURSO;
    const bool interrompido = ev[i].fim == ALARME_FIM_INTERROMPIDO;
    o["emCurso"] = emCurso;
    o["interrompido"] = interrompido;
    if (emCurso || interrompido || ev[i].fim <= 1 || ev[i].inicio == 0) {
      o["fim"] = nullptr;
    } else {
      o["fim"] = ev[i].fim;
    }
    uint32_t fimRef = 0;
    if (emCurso && e.horaValida) {
      fimRef = e.epochLocal;
    } else if (!emCurso && !interrompido && ev[i].fim > 1) {
      fimRef = ev[i].fim;
    }
    if (fimRef != 0 && ev[i].inicio != 0 && fimRef >= ev[i].inicio) {
      o["duracaoS"] = fimRef - ev[i].inicio;
    } else {
      o["duracaoS"] = nullptr;
    }
  }
  json(r, 200, d);
}

// ----------------------------------------------------------------------------
// GET /api/sistema
// ----------------------------------------------------------------------------
static const char* motivoReset() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "energia ligada";
    case ESP_RST_SW: return "reinício por software";
    case ESP_RST_PANIC: return "erro (panic)";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT: return "watchdog";
    case ESP_RST_BROWNOUT: return "queda de tensão (brownout)";
    case ESP_RST_EXT: return "botão EN/reset";
    case ESP_RST_DEEPSLEEP: return "deep sleep";
    default: return "outro";
  }
}

static void apiSistema(const RequisicaoApi& q, RespostaApi& r) {
  EstadoSistema e;
  Configuracao c;
  if (!copiarEstado(e, c)) return ocupado(r);
  JsonDocument d;
  d["versao"] = FIRMWARE_VERSAO;
  d["compilado"] = __DATE__ " " __TIME__;
  d["simulacao"] = e.simulacao;
  d["uptime"] = e.uptimeS;
  d["motivoReset"] = motivoReset();
  d["chip"] = ESP.getChipModel();
  d["memoriaLivre"] = ESP.getFreeHeap();
  d["memoriaMinima"] = ESP.getMinFreeHeap();
  d["fsUsado"] = LittleFS.usedBytes();
  d["fsTotal"] = LittleFS.totalBytes();
  d["registrosHistorico"] = historico::quantidade();
  d["transporte"] = q.transporte;

  JsonObject w = d["wifi"].to<JsonObject>();
  w["apSsid"] = WIFI_AP_SSID;
  w["apIp"] = WiFi.softAPIP().toString();
  w["clientes"] = WiFi.softAPgetStationNum();
  w["staSsid"] = c.staSsid;
  const bool conectado = WiFi.status() == WL_CONNECTED;
  w["staConectado"] = conectado;
  if (conectado) {
    w["staIp"] = WiFi.localIP().toString();
    w["rssi"] = WiFi.RSSI();
  } else {
    w["staIp"] = nullptr;
    w["rssi"] = nullptr;
  }
  w["mdns"] = MDNS_NOME ".local";

  JsonObject b = d["ble"].to<JsonObject>();
  b["nome"] = ble::nome();
  b["conectado"] = ble::conectado();

  JsonObject rel = d["reles"].to<JsonObject>();
  const char* nomes[NUM_RELES] = {"quente", "fria", "reserva"};
  for (uint8_t i = 0; i < NUM_RELES; i++) {
    JsonObject o = rel[nomes[i]].to<JsonObject>();
    o["acionamentos"] = e.contadores[i].acionamentos;
    o["horas"] = serialized(String(e.contadores[i].segundosLigado / 3600.0f, 2));
  }

  JsonObject s = d["sensores"].to<JsonObject>();
  if (e.dsOk && temperaturaPlausivel(e.tempDs) && e.tempDs != DS18B20_DESCONECTADO) {
    s["ds18b20"] = num1(e.tempDs);
  } else {
    s["ds18b20"] = nullptr;
  }
  if (e.dhtOk && temperaturaPlausivel(e.tempDht)) {
    s["dht22"] = num1(e.tempDht);
  } else {
    s["dht22"] = nullptr;
  }
  if (!s["ds18b20"].isNull() && !s["dht22"].isNull()) {
    const float dif = fabsf(e.tempDs - e.tempDht);
    s["diferenca"] = num1(dif);
    s["alertaDiferenca"] = dif > 2.0f;
  } else {
    s["diferenca"] = nullptr;
    s["alertaDiferenca"] = false;
  }
  s["emUso"] = nomeFonte(e.temp.fonte);
  d["rtc"]["presente"] = e.rtcPresente;
  d["rtc"]["horaValida"] = e.horaValida;
  if (e.rtcPresente && !isnan(e.tempRtc)) {
    d["rtc"]["temperatura"] = num1(e.tempRtc);
  } else {
    d["rtc"]["temperatura"] = nullptr;
  }
  json(r, 200, d);
}

// ----------------------------------------------------------------------------
// Roteamento
// ----------------------------------------------------------------------------
void iniciar() {
  if (mutexApi == nullptr) mutexApi = xSemaphoreCreateMutex();
  memset(sessoes, 0, sizeof(sessoes));
}

void tratar(const RequisicaoApi& q, RespostaApi& r) {
  if (mutexApi == nullptr || xSemaphoreTake(mutexApi, pdMS_TO_TICKS(300)) != pdTRUE) return ocupado(r);
  const bool get = q.metodo == "GET";
  const bool post = q.metodo == "POST";
  const String& p = q.caminho;

  if (get && p == "/api/estado") apiEstado(q, r);
  else if (post && p == "/api/login") apiLogin(q, r);
  else if (post && p == "/api/logout") apiLogout(q, r);
  else if (post && p == "/api/controle") apiControle(q, r);
  else if (get && p == "/api/config") apiConfigGet(q, r);
  else if (post && p == "/api/config") apiConfigPost(q, r);
  else if (get && p == "/api/historico") apiHistorico(q, r);
  else if (get && p == "/api/historico.csv") apiHistoricoCsv(q, r);
  else if (get && p == "/api/alarmes") apiAlarmes(q, r);
  else if (post && p == "/api/rtc") apiRtc(q, r);
  else if (get && p == "/api/sistema") apiSistema(q, r);
  else if (post && p == "/api/reiniciar") apiReiniciar(q, r);
  else erro(r, 404, "Endpoint não encontrado.");

  xSemaphoreGive(mutexApi);
}

}  // namespace api
