// =============================================================================
// controle.cpp - lógica de decisão do AviControl (funções PURAS)
// Sem Arduino, sem hardware: compilado também no computador para os testes.
// =============================================================================
#include "controle.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

namespace avi {

// ----------------------------------------------------------------------------
// Configuração padrão (Tabela 1 e Quadro 3 do TCC)
// ----------------------------------------------------------------------------
ConfigControle configPadrao() {
  ConfigControle c{};
  c.fase = Fase::FRANGO;
  c.semanaFixa = 0;
  c.diaAlojamento = 0;  // definido no primeiro boot com hora válida
  c.horarios[HOR_FRANGO_SEM1] = {0 * 60 + 30, 23 * 60 + 30};   // 00:30 - 23:30
  c.horarios[HOR_FRANGO_SEM2_6] = {4 * 60, 22 * 60};           // 04:00 - 22:00
  c.horarios[HOR_POEDEIRA] = {4 * 60, 20 * 60};                // 04:00 - 20:00
  c.horarios[HOR_CRIA_SEM1] = {1 * 60, 23 * 60};               // 01:00 - 23:00 (sugestão)
  c.horarios[HOR_CRIA_SEM2_6] = {5 * 60, 19 * 60};             // 05:00 - 19:00 (sugestão)
  c.transicaoMin = 30;
  c.luz24h = true;
  c.histerese = 2.0f;
  c.faixaPoedeira = {20.0f, 28.0f};
  return c;
}

// ----------------------------------------------------------------------------
// Datas (algoritmo "days from civil" de Howard Hinnant)
// ----------------------------------------------------------------------------
int32_t diasDesdeEpoch(int ano, unsigned mes, unsigned dia) {
  ano -= (mes <= 2) ? 1 : 0;
  const int era = (ano >= 0 ? ano : ano - 399) / 400;
  const unsigned yoe = (unsigned)(ano - era * 400);
  const unsigned mp = (mes > 2) ? (mes - 3) : (mes + 9);
  const unsigned doy = (153 * mp + 2) / 5 + dia - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (int32_t)doe - 719468;
}

void dataDeDias(int32_t z, int& ano, unsigned& mes, unsigned& dia) {
  z += 719468;
  const int32_t era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = (unsigned)(z - era * 146097);
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  int y = (int)yoe + (int)era * 400;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  dia = doy - (153 * mp + 2) / 5 + 1;
  mes = (mp < 10) ? mp + 3 : mp - 9;
  ano = y + ((mes <= 2) ? 1 : 0);
}

bool dataValida(int ano, unsigned mes, unsigned dia) {
  if (ano < 2000 || ano > 2099 || mes < 1 || mes > 12 || dia < 1) return false;
  static const uint8_t diasMes[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  unsigned max = diasMes[mes - 1];
  const bool bissexto = (ano % 4 == 0 && ano % 100 != 0) || (ano % 400 == 0);
  if (mes == 2 && bissexto) max = 29;
  return dia <= max;
}

bool lerDataIso(const char* t, int32_t& dias) {
  if (t == nullptr || strlen(t) != 10 || t[4] != '-' || t[7] != '-') return false;
  for (int i = 0; i < 10; i++) {
    if (i == 4 || i == 7) continue;
    if (t[i] < '0' || t[i] > '9') return false;
  }
  const int ano = (t[0] - '0') * 1000 + (t[1] - '0') * 100 + (t[2] - '0') * 10 + (t[3] - '0');
  const unsigned mes = (unsigned)((t[5] - '0') * 10 + (t[6] - '0'));
  const unsigned dia = (unsigned)((t[8] - '0') * 10 + (t[9] - '0'));
  if (!dataValida(ano, mes, dia)) return false;
  dias = diasDesdeEpoch(ano, mes, dia);
  return true;
}

void formatarDataIso(int32_t dias, char* destino) {
  int a;
  unsigned m, d;
  dataDeDias(dias, a, m, d);
  snprintf(destino, 11, "%04d-%02u-%02u", a, m, d);
}

// ----------------------------------------------------------------------------
// Fase do lote
// ----------------------------------------------------------------------------
uint8_t semanaDoLote(int32_t diaHoje, int32_t diaAlojamento, uint8_t semanaFixa) {
  if (semanaFixa >= 1 && semanaFixa <= SEMANAS_FRANGO) return semanaFixa;
  if (diaHoje < diaAlojamento) return 1;
  const int32_t semana = (diaHoje - diaAlojamento) / 7 + 1;
  if (semana > SEMANAS_FRANGO) return SEMANAS_FRANGO;
  return (uint8_t)semana;
}

// Tabela 1 do TCC (frango de corte)
Faixa faixaFrango(uint8_t semana) {
  static const Faixa tabela[SEMANAS_FRANGO] = {
      {32.0f, 35.0f}, {29.0f, 32.0f}, {26.0f, 29.0f},
      {23.0f, 26.0f}, {20.0f, 23.0f}, {19.0f, 21.0f}};
  if (semana < 1) semana = 1;
  if (semana > SEMANAS_FRANGO) semana = SEMANAS_FRANGO;
  return tabela[semana - 1];
}

Faixa faixaAlvo(const ConfigControle& c, uint8_t semana) {
  if (c.fase == Fase::POEDEIRA) return c.faixaPoedeira;
  return faixaFrango(semana);  // frango e cria: curva semanal de aquecimento
}

Horario horarioAtivo(const ConfigControle& c, uint8_t semana) {
  if (c.fase == Fase::POEDEIRA) return c.horarios[HOR_POEDEIRA];
  if (c.fase == Fase::CRIA) return c.horarios[semana <= 1 ? HOR_CRIA_SEM1 : HOR_CRIA_SEM2_6];
  if (semana <= 1) return c.horarios[HOR_FRANGO_SEM1];
  return c.horarios[HOR_FRANGO_SEM2_6];
}

// ----------------------------------------------------------------------------
// Programa de luz (intervalos podem passar da meia-noite)
// ----------------------------------------------------------------------------
bool dentroDoHorario(uint16_t minuto, Horario h) {
  if (h.liga == h.desliga) return false;  // período vazio (a validação impede)
  if (h.liga < h.desliga) return minuto >= h.liga && minuto < h.desliga;
  // Passa da meia-noite, ex.: 18:00 -> 06:00
  return minuto >= h.liga || minuto < h.desliga;
}

Saida saidaHorario(uint16_t minuto, Horario h, uint16_t transicaoMin) {
  if (!dentroDoHorario(minuto, h)) return Saida::DESLIGADA;
  const uint16_t duracao = (uint16_t)((h.desliga + MINUTOS_DIA - h.liga) % MINUTOS_DIA);
  const uint16_t decorrido = (uint16_t)((minuto + MINUTOS_DIA - h.liga) % MINUTOS_DIA);
  const uint16_t restante = (uint16_t)(duracao - decorrido);  // 1..duracao
  if (decorrido < transicaoMin || restante <= transicaoMin) return Saida::QUENTE;
  return Saida::FRIA;
}

// ----------------------------------------------------------------------------
// Histerese
// ----------------------------------------------------------------------------
float alvoAquecimento(Faixa f, float h) {
  const float v = f.min + h;
  return (v < f.max) ? v : f.max;
}

float alvoResfriamento(Faixa f, float h) {
  const float v = f.max - h;
  return (v > f.min) ? v : f.min;
}

static EstadoTermico avaliarNormal(float t, Faixa f) {
  if (t < f.min) return EstadoTermico::AQUECENDO;
  if (t > f.max) return EstadoTermico::ESFRIANDO;
  return EstadoTermico::NORMAL;
}

EstadoTermico atualizarHisterese(EstadoTermico atual, float t, Faixa f, float h) {
  switch (atual) {
    case EstadoTermico::AQUECENDO:
      if (t >= alvoAquecimento(f, h)) return avaliarNormal(t, f);
      return EstadoTermico::AQUECENDO;
    case EstadoTermico::ESFRIANDO:
      if (t <= alvoResfriamento(f, h)) return avaliarNormal(t, f);
      return EstadoTermico::ESFRIANDO;
    case EstadoTermico::NORMAL:
    default:
      return avaliarNormal(t, f);
  }
}

// ----------------------------------------------------------------------------
// Decisão do modo automático
// ----------------------------------------------------------------------------
static Motivo motivoDoHorario(Saida s) {
  if (s == Saida::QUENTE) return Motivo::HORARIO_TRANSICAO;
  if (s == Saida::DESLIGADA) return Motivo::ESCURO;
  return Motivo::HORARIO;
}

DecisaoAuto decidirAutomatico(const EntradaAuto& e) {
  DecisaoAuto d{Saida::DESLIGADA, EstadoTermico::NORMAL, Motivo::ESCURO};

  const Saida sh = e.horaValida ? saidaHorario(e.minuto, e.horario, e.transicaoMin) : Saida::DESLIGADA;

  // Regra 24 h desligada: só o programa de luz (com período escuro).
  // Exceção segura: sem hora válida não há como seguir o horário, então o
  // controle passa a ser feito pela temperatura (como na regra 24 h).
  if (!e.luz24h && e.horaValida) {
    d.saida = sh;
    d.motivo = motivoDoHorario(sh);
    return d;
  }

  // Sem temperatura válida: segue o horário; fora do horário, QUENTE.
  if (!e.tempValida) {
    d.saida = (sh == Saida::DESLIGADA) ? Saida::QUENTE : sh;
    d.motivo = Motivo::SEM_SENSOR;
    return d;
  }

  d.estado = atualizarHisterese(e.estadoAnterior, e.temp, e.faixa, e.histerese);
  switch (d.estado) {
    case EstadoTermico::AQUECENDO:
      d.saida = Saida::QUENTE;
      d.motivo = Motivo::AQUECENDO;
      break;
    case EstadoTermico::ESFRIANDO:
      d.saida = Saida::FRIA;
      d.motivo = Motivo::ESFRIANDO;
      break;
    case EstadoTermico::NORMAL:
    default:
      if (!e.horaValida) {
        d.saida = Saida::QUENTE;
        d.motivo = Motivo::SEM_HORA;
      } else if (sh == Saida::DESLIGADA) {
        d.saida = Saida::QUENTE;  // a luz nunca apaga no automático com regra 24 h
        d.motivo = Motivo::FORA_HORARIO_24H;
      } else {
        d.saida = sh;
        d.motivo = motivoDoHorario(sh);
      }
      break;
  }
  return d;
}

Saida decidirSaida(Modo modo, Saida saidaManual, Saida saidaAutomatica) {
  switch (modo) {
    case Modo::MONITORAMENTO: return Saida::DESLIGADA;
    case Modo::MANUAL: return saidaManual;
    case Modo::AUTOMATICO:
    default: return saidaAutomatica;
  }
}

Motivo motivoFinal(Modo modo, Motivo motivoAutomatico) {
  if (modo == Modo::MONITORAMENTO) return Motivo::MONITORAMENTO;
  if (modo == Modo::MANUAL) return Motivo::MANUAL;
  return motivoAutomatico;
}

// ----------------------------------------------------------------------------
// Sensores
// ----------------------------------------------------------------------------
bool temperaturaPlausivel(float t) {
  if (isnan(t) || isinf(t)) return false;
  return t >= TEMP_MIN_PLAUSIVEL && t <= TEMP_MAX_PLAUSIVEL;
}

LeituraTemp escolherTemperatura(bool dsOk, float ds, bool dhtOk, float dht) {
  if (dsOk && ds != DS18B20_DESCONECTADO && temperaturaPlausivel(ds)) {
    return {true, ds, FonteTemp::DS18B20};
  }
  if (dhtOk && temperaturaPlausivel(dht)) {
    return {true, dht, FonteTemp::DHT22};
  }
  return {false, 0.0f, FonteTemp::NENHUMA};
}

float MediaMovel::adicionar(float v) {
  buf_[pos_] = v;
  pos_ = (uint8_t)((pos_ + 1) % N);
  if (n_ < N) n_++;
  float soma = 0.0f;
  for (uint8_t i = 0; i < n_; i++) soma += buf_[i];
  return soma / (float)n_;
}

LeituraTemp FiltroTemperatura::aplicar(LeituraTemp l) {
  if (!l.valida) {
    media.limpar();
    ultimaFonte = FonteTemp::NENHUMA;
    return l;
  }
  if (l.fonte != ultimaFonte) {
    media.limpar();  // não mistura leituras de sensores diferentes
    ultimaFonte = l.fonte;
  }
  l.valor = media.adicionar(l.valor);
  return l;
}

// ----------------------------------------------------------------------------
// Alarme
// ----------------------------------------------------------------------------
TipoAlarme classificarAlarme(bool tempValida, float temp, Faixa f) {
  if (!tempValida) return TipoAlarme::SENSOR;
  if (temp < f.min) return TipoAlarme::TEMP_BAIXA;
  if (temp > f.max) return TipoAlarme::TEMP_ALTA;
  return TipoAlarme::NENHUM;
}

void atualizarAlarme(EstadoAlarme& a, bool tempValida, float temp, Faixa f) {
  a.tipo = classificarAlarme(tempValida, temp, f);
  if (a.tipo == TipoAlarme::NENHUM) a.silenciado = false;  // rearma sozinho
}

bool silenciarAlarme(EstadoAlarme& a) {
  if (!alarmeAtivo(a) || a.silenciado) return false;
  a.silenciado = true;
  return true;
}

bool buzzerDeveTocar(const EstadoAlarme& a, uint32_t msDesdeInicio) {
  if (!alarmeAtivo(a) || a.silenciado) return false;
  return (msDesdeInicio % 2000UL) < 200UL;  // bipe de 200 ms a cada 2 s
}

// ----------------------------------------------------------------------------
// Relés (tempo mínimo entre trocas)
// ----------------------------------------------------------------------------
bool atualizarRele(EstadoRele& r, bool desejado, uint32_t agoraMs, uint32_t intervaloMinMs) {
  if (desejado == r.ligado) return false;
  // Subtração sem sinal: funciona mesmo quando millis() dá a volta (~49 dias)
  if (r.jaTrocou && (uint32_t)(agoraMs - r.ultimaTrocaMs) < intervaloMinMs) return false;
  r.ligado = desejado;
  r.jaTrocou = true;
  r.ultimaTrocaMs = agoraMs;
  return true;
}

Saida saidaDeReles(bool quente, bool fria) {
  if (quente && fria) return Saida::QUENTE_FRIA;
  if (quente) return Saida::QUENTE;
  if (fria) return Saida::FRIA;
  return Saida::DESLIGADA;
}

Saida proximaSaidaManual(Saida s) {
  switch (s) {
    case Saida::DESLIGADA: return Saida::QUENTE;
    case Saida::QUENTE: return Saida::FRIA;
    case Saida::FRIA: return Saida::QUENTE_FRIA;
    case Saida::QUENTE_FRIA:
    default: return Saida::DESLIGADA;
  }
}

Modo proximoModo(Modo m) {
  switch (m) {
    case Modo::AUTOMATICO: return Modo::MANUAL;
    case Modo::MANUAL: return Modo::MONITORAMENTO;
    case Modo::MONITORAMENTO:
    default: return Modo::AUTOMATICO;
  }
}

// ----------------------------------------------------------------------------
// Simulação térmica simples (1ª ordem)
//   dT/dt = k (Tamb - T) + ganho das lâmpadas
//   halógenas: equilíbrio ~Tamb + 20 °C | LEDs: ~Tamb + 2,5 °C
// ----------------------------------------------------------------------------
float simularTemperatura(float t, bool quente, bool fria, float dtSeg, float ambiente) {
  const float k = 0.01f;            // 1/s (constante de tempo ~100 s)
  const float ganhoQuente = 0.20f;  // °C/s
  const float ganhoFria = 0.025f;   // °C/s
  float dTdt = k * (ambiente - t);
  if (quente) dTdt += ganhoQuente;
  if (fria) dTdt += ganhoFria;
  return t + dTdt * dtSeg;
}

float simularUmidade(float t) {
  float u = 70.0f - (t - 22.0f) * 1.2f;
  if (u < 30.0f) u = 30.0f;
  if (u > 95.0f) u = 95.0f;
  return u;
}

// ----------------------------------------------------------------------------
// Validação
// ----------------------------------------------------------------------------
const char* validarConfig(const ConfigControle& c) {
  if (c.fase != Fase::FRANGO && c.fase != Fase::POEDEIRA && c.fase != Fase::CRIA) return "Fase inválida.";
  if (c.semanaFixa > SEMANAS_FRANGO) return "Semana fixa deve ser 0 (automática) ou de 1 a 6.";
  if (c.diaAlojamento != 0) {
    int a;
    unsigned m, d;
    dataDeDias(c.diaAlojamento, a, m, d);
    if (a < 2020 || a > 2099) return "Data de alojamento fora do intervalo 2020-2099.";
  }
  for (uint8_t i = 0; i < NUM_HORARIOS; i++) {
    const Horario& h = c.horarios[i];
    if (h.liga >= MINUTOS_DIA || h.desliga >= MINUTOS_DIA) return "Horário inválido (use HH:MM entre 00:00 e 23:59).";
    if (h.liga == h.desliga) return "Os horários de ligar e desligar não podem ser iguais.";
  }
  if (c.transicaoMin > 180) return "Transição deve ficar entre 0 e 180 minutos.";
  if (isnan(c.histerese) || c.histerese < 0.5f || c.histerese > 10.0f) return "Histerese deve ficar entre 0,5 e 10 °C.";
  const Faixa& p = c.faixaPoedeira;
  if (isnan(p.min) || isnan(p.max)) return "Limites da poedeira inválidos.";
  if (p.min < 0.0f || p.max > 45.0f) return "Limites da poedeira devem ficar entre 0 e 45 °C.";
  if (p.max - p.min < 1.0f) return "O limite alto deve ser pelo menos 1 °C maior que o baixo.";
  return nullptr;
}

const char* validarSenhaAp(const char* s) {
  const size_t n = (s != nullptr) ? strlen(s) : 0;
  if (n < 8 || n > 63) return "A senha do Wi-Fi do equipamento deve ter de 8 a 63 caracteres.";
  return nullptr;
}

const char* validarSenhaApp(const char* s) {
  const size_t n = (s != nullptr) ? strlen(s) : 0;
  if (n < 4 || n > 32) return "A senha do aplicativo deve ter de 4 a 32 caracteres.";
  return nullptr;
}

const char* validarSsid(const char* s) {
  if (s == nullptr) return nullptr;
  if (strlen(s) > 32) return "O nome da rede (SSID) deve ter no máximo 32 caracteres.";
  return nullptr;
}

const char* validarSenhaSta(const char* s) {
  const size_t n = (s != nullptr) ? strlen(s) : 0;
  if (n != 0 && (n < 8 || n > 63)) return "A senha da rede da propriedade deve ter de 8 a 63 caracteres (ou ficar vazia).";
  return nullptr;
}

const char* validarPotencia(float w) {
  if (isnan(w) || w < 0.0f || w > 500.0f) return "A potência de cada lâmpada deve ficar entre 0 e 500 W.";
  return nullptr;
}

// ----------------------------------------------------------------------------
// Textos
// ----------------------------------------------------------------------------
const char* nomeModo(Modo m) {
  switch (m) {
    case Modo::AUTOMATICO: return "AUTOMATICO";
    case Modo::MANUAL: return "MANUAL";
    case Modo::MONITORAMENTO: return "MONITORAMENTO";
  }
  return "?";
}

const char* nomeSaida(Saida s) {
  switch (s) {
    case Saida::DESLIGADA: return "DESLIGADA";
    case Saida::QUENTE: return "QUENTE";
    case Saida::FRIA: return "FRIA";
    case Saida::QUENTE_FRIA: return "QUENTE+FRIA";
  }
  return "?";
}

const char* nomeFase(Fase f) {
  switch (f) {
    case Fase::POEDEIRA: return "POEDEIRA";
    case Fase::CRIA: return "CRIA";
    case Fase::FRANGO: break;
  }
  return "FRANGO";
}

const char* nomeFonte(FonteTemp f) {
  switch (f) {
    case FonteTemp::DS18B20: return "DS18B20";
    case FonteTemp::DHT22: return "DHT22";
    case FonteTemp::SIMULADA: return "SIMULADA";
    case FonteTemp::NENHUMA: break;
  }
  return "NENHUMA";
}

const char* nomeAlarme(TipoAlarme t) {
  switch (t) {
    case TipoAlarme::TEMP_BAIXA: return "TEMP_BAIXA";
    case TipoAlarme::TEMP_ALTA: return "TEMP_ALTA";
    case TipoAlarme::SENSOR: return "SENSOR";
    case TipoAlarme::NENHUM: break;
  }
  return "NENHUM";
}

const char* nomeEstadoTermico(EstadoTermico e) {
  switch (e) {
    case EstadoTermico::AQUECENDO: return "AQUECENDO";
    case EstadoTermico::ESFRIANDO: return "ESFRIANDO";
    case EstadoTermico::NORMAL: break;
  }
  return "NORMAL";
}

bool modoDeTexto(const char* t, Modo& m) {
  if (t == nullptr) return false;
  if (strcmp(t, "AUTOMATICO") == 0) { m = Modo::AUTOMATICO; return true; }
  if (strcmp(t, "MANUAL") == 0) { m = Modo::MANUAL; return true; }
  if (strcmp(t, "MONITORAMENTO") == 0) { m = Modo::MONITORAMENTO; return true; }
  return false;
}

bool saidaDeTexto(const char* t, Saida& s) {
  if (t == nullptr) return false;
  if (strcmp(t, "DESLIGADA") == 0) { s = Saida::DESLIGADA; return true; }
  if (strcmp(t, "QUENTE") == 0) { s = Saida::QUENTE; return true; }
  if (strcmp(t, "FRIA") == 0) { s = Saida::FRIA; return true; }
  if (strcmp(t, "QUENTE+FRIA") == 0 || strcmp(t, "QUENTE_FRIA") == 0) { s = Saida::QUENTE_FRIA; return true; }
  return false;
}

bool faseDeTexto(const char* t, Fase& f) {
  if (t == nullptr) return false;
  if (strcmp(t, "FRANGO") == 0) { f = Fase::FRANGO; return true; }
  if (strcmp(t, "POEDEIRA") == 0) { f = Fase::POEDEIRA; return true; }
  if (strcmp(t, "CRIA") == 0) { f = Fase::CRIA; return true; }
  return false;
}

bool horaDeTexto(const char* t, uint16_t& minutos) {
  if (t == nullptr || strlen(t) != 5 || t[2] != ':') return false;
  if (t[0] < '0' || t[0] > '9' || t[1] < '0' || t[1] > '9' || t[3] < '0' || t[3] > '9' || t[4] < '0' || t[4] > '9') return false;
  const int hh = (t[0] - '0') * 10 + (t[1] - '0');
  const int mm = (t[3] - '0') * 10 + (t[4] - '0');
  if (hh > 23 || mm > 59) return false;
  minutos = (uint16_t)(hh * 60 + mm);
  return true;
}

void formatarHora(uint16_t minutos, char* destino) {
  snprintf(destino, 6, "%02u:%02u", (unsigned)((minutos / 60) % 24), (unsigned)(minutos % 60));
}

}  // namespace avi
