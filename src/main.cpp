// =============================================================================
// AviControl - controlador de iluminação e temperatura para galinheiro
// TCC - Eletrotécnica
//
// Laço principal NÃO bloqueante:
//   - a cada 2 s: lê sensores, decide a saída, atualiza alarme, display,
//     serial, histórico e publica o estado para o aplicativo;
//   - a cada volta: botões, comandos do aplicativo, relés (proteção de 30 s),
//     buzzer e watchdog.
// Quem decide é sempre este laço. O aplicativo só lê e envia pedidos.
// =============================================================================
#include <Arduino.h>
#include <LittleFS.h>
#include <Wire.h>
#include <esp_idf_version.h>
#include <esp_task_wdt.h>

#include "alarme.h"
#include "api.h"
#include "armazenamento.h"
#include "ble.h"
#include "botoes.h"
#include "config.h"
#include "controle.h"
#include "display.h"
#include "estado.h"
#include "historico.h"
#include "relogio.h"
#include "saidas.h"
#include "sensores.h"
#include "web.h"

using namespace avi;

// Dados de posse exclusiva do laço de controle
static Configuracao cfg;
static EstadoSistema est;
static FiltroTemperatura filtro;
static bool reservaDesejada = false;  // relé reserva sempre começa desligado
static uint8_t ultimaSemanaSalva = 1;
static uint32_t ultimoCicloMs = 0;
static uint32_t ultimoSalvarContadoresMs = 0;
static uint32_t ultimoSlotHistorico = 0;
static bool redesenhar = false;

static Botao botaoModo(PINO_BOTAO_MODO);
static Botao botaoSelecao(PINO_BOTAO_SELECAO);

// ----------------------------------------------------------------------------
// Watchdog
// ----------------------------------------------------------------------------
static void iniciarWatchdog() {
#if ESP_IDF_VERSION_MAJOR >= 5
  esp_task_wdt_config_t c = {};
  c.timeout_ms = WATCHDOG_TIMEOUT_S * 1000;
  c.idle_core_mask = 0;
  c.trigger_panic = true;
  esp_task_wdt_reconfigure(&c);
#else
  esp_task_wdt_init(WATCHDOG_TIMEOUT_S, true);
#endif
  esp_task_wdt_add(nullptr);  // vigia a tarefa do loop()
}

// ----------------------------------------------------------------------------
// Persistência
// ----------------------------------------------------------------------------
static void salvarConfig() { armazenamento::salvarConfig(cfg); }

static void salvarContadores() {
  ContadorRele c[NUM_RELES];
  saidas::obterContadores(c);
  armazenamento::salvarContadores(c, NUM_RELES);
}

// ----------------------------------------------------------------------------
// Fase do lote, faixa e horário
// ----------------------------------------------------------------------------
static void atualizarFase() {
  if (est.horaValida) {
    const int32_t hoje = diaDoEpoch(est.epochLocal);
    if (cfg.ctrl.diaAlojamento == 0) {
      // Primeiro uso com hora válida: considera que o lote começa hoje
      cfg.ctrl.diaAlojamento = hoje;
      salvarConfig();
    }
    est.semana = semanaDoLote(hoje, cfg.ctrl.diaAlojamento, cfg.ctrl.semanaFixa);
  } else if (cfg.ctrl.semanaFixa != 0) {
    est.semana = cfg.ctrl.semanaFixa;
  } else {
    est.semana = ultimaSemanaSalva;  // sem relógio: mantém a última semana conhecida
  }
  if (est.semana != ultimaSemanaSalva) {
    ultimaSemanaSalva = est.semana;
    armazenamento::salvarUltimaSemana(est.semana);
  }
  est.faixa = faixaAlvo(cfg.ctrl, est.semana);
  est.horario = horarioAtivo(cfg.ctrl, est.semana);
}

// ----------------------------------------------------------------------------
// Decisão (usa a última leitura; pode ser chamada a qualquer momento)
// ----------------------------------------------------------------------------
static void decidir() {
  EntradaAuto e{};
  e.horaValida = est.horaValida;
  e.minuto = minutoDoDia(est.epochLocal);
  e.horario = est.horario;
  e.transicaoMin = cfg.ctrl.transicaoMin;
  e.luz24h = cfg.ctrl.luz24h;
  e.tempValida = est.temp.valida;
  e.temp = est.temp.valor;
  e.faixa = est.faixa;
  e.histerese = cfg.ctrl.histerese;
  e.estadoAnterior = est.estadoTermico;
  const DecisaoAuto d = decidirAutomatico(e);
  est.estadoTermico = d.estado;
  est.saidaDesejada = decidirSaida(cfg.modo, cfg.saidaManual, d.saida);
  est.motivo = motivoFinal(cfg.modo, d.motivo);
  est.reservaDesejada = reservaDesejada;
}

// ----------------------------------------------------------------------------
// Publica uma cópia do estado para o servidor web (sem esperar)
// ----------------------------------------------------------------------------
static void publicar() {
  est.saidaAtual = saidas::atual();
  est.reservaLigada = saidas::reservaLigada();
  saidas::obterContadores(est.contadores);
  est.uptimeS = millis() / 1000UL;
  Trava t(5);
  if (!t.ok()) return;  // tenta de novo no próximo ciclo
  compartilhado::estado = est;
  compartilhado::config = cfg;
}

// ----------------------------------------------------------------------------
// Serial: HH:MM;temperatura;umidade;MODO;SAIDA
// ----------------------------------------------------------------------------
static void imprimirSerial() {
  char hora[6] = "--:--";
  if (est.horaValida) formatarHora(minutoDoDia(est.epochLocal), hora);
  char temp[10] = "--";
  if (est.temp.valida) snprintf(temp, sizeof(temp), "%.2f", est.temp.valor);
  char umid[6] = "--";
  if (est.umidValida) snprintf(umid, sizeof(umid), "%.0f", est.umidade);
  Serial.printf("%s;%s;%s;%s;%s\n", hora, temp, umid, nomeModo(cfg.modo), nomeSaida(saidas::atual()));
}

// ----------------------------------------------------------------------------
// Histórico a cada 5 min (alinhado ao relógio)
// ----------------------------------------------------------------------------
static void registrarHistorico() {
  if (!est.horaValida) return;
  const uint32_t slot = est.epochLocal / INTERVALO_HISTORICO_S;
  if (ultimoSlotHistorico == 0 || slot < ultimoSlotHistorico) {
    ultimoSlotHistorico = slot;  // primeiro ciclo ou relógio acertado para trás
    return;
  }
  if (slot == ultimoSlotHistorico) return;
  ultimoSlotHistorico = slot;

  Registro r;
  r.epoch = slot * INTERVALO_HISTORICO_S;
  r.temp10 = est.temp.valida ? (int16_t)lroundf(est.temp.valor * 10.0f) : HIST_TEMP_INVALIDA;
  r.umid = est.umidValida ? (uint8_t)lroundf(est.umidade) : HIST_UMID_INVALIDA;
  r.flags = (uint8_t)((uint8_t)saidas::atual() & HF_SAIDA_MASCARA);
  r.flags |= (uint8_t)(((uint8_t)cfg.modo & 0x03) << HF_MODO_DESLOC);
  if (alarmeAtivo(est.alarme)) r.flags |= HF_ALARME;
  if (est.temp.valida && est.temp.fonte == FonteTemp::DHT22) r.flags |= HF_SENSOR_RESERVA;
  if (saidas::reservaLigada()) r.flags |= HF_RELE_RESERVA;
  historico::registrar(r);
}

// ----------------------------------------------------------------------------
// Ciclo de controle (a cada 2 s)
// ----------------------------------------------------------------------------
static void cicloControle(uint32_t agoraMs) {
  // Relógio
  relogio::atualizar();
  est.horaValida = relogio::horaValida();
  est.epochLocal = relogio::agora();
  est.rtcPresente = relogio::rtcPresente();
  est.tempRtc = relogio::temperaturaRtc();

  // Sensores
#if MODO_SIMULACAO
  const Saida s = saidas::atual();
  sensores::simular(saidaTemQuente(s), saidaTemFria(s), INTERVALO_CICLO_MS / 1000.0f);
#endif
  const sensores::Bruto b = sensores::ler();
  est.dsOk = b.dsOk;
  est.tempDs = b.ds;
  est.dhtOk = b.dhtOk;
  est.tempDht = b.dhtT;
  est.umidValida = b.umidOk;
  est.umidade = b.umidOk ? b.umid : 0.0f;
  est.temp = filtro.aplicar(escolherTemperatura(b.dsOk, b.ds, b.dhtOk, b.dhtT));

  // Decisão
  atualizarFase();
  decidir();

  // Alarme
  alarme::atualizar(est.temp.valida, est.temp.valor, est.faixa, est.horaValida ? est.epochLocal : 0, agoraMs);
  est.alarme = alarme::estado();

  // Relés já no ciclo (a proteção de 30 s é aplicada dentro)
  saidas::aplicar(est.saidaDesejada, reservaDesejada, agoraMs);

  registrarHistorico();
  imprimirSerial();
  redesenhar = true;
  publicar();
}

// ----------------------------------------------------------------------------
// Botões
//   MODO: AUTOMATICO -> MANUAL -> MONITORAMENTO -> ...
//   SELEÇÃO: se o alarme estiver tocando, silencia; senão, no MANUAL,
//            percorre DESLIGADA -> QUENTE -> FRIA -> QUENTE+FRIA
// ----------------------------------------------------------------------------
static void tratarBotoes(uint32_t agoraMs) {
  bool mudou = false;
  if (botaoModo.pressionado(agoraMs)) {
    cfg.modo = proximoModo(cfg.modo);
    salvarConfig();
    mudou = true;
  }
  if (botaoSelecao.pressionado(agoraMs)) {
    if (alarme::silenciar()) {
      mudou = true;
    } else if (cfg.modo == Modo::MANUAL) {
      cfg.saidaManual = proximaSaidaManual(cfg.saidaManual);
      salvarConfig();
      mudou = true;
    }
  }
  if (mudou) {
    est.alarme = alarme::estado();
    decidir();
    redesenhar = true;
    publicar();
  }
}

// ----------------------------------------------------------------------------
// Comandos vindos do aplicativo
// ----------------------------------------------------------------------------
static void tratarComandosWeb(uint32_t agoraMs) {
  ComandosPendentes c;
  {
    Trava t(2);
    if (!t.ok()) return;
    const ComandosPendentes& p = compartilhado::comandos;
    if (!p.temModo && !p.temSaida && !p.silenciar && !p.temReserva && !p.temConfig && !p.temRtc && !p.reiniciar) return;
    c = p;
    memset(&compartilhado::comandos, 0, sizeof(compartilhado::comandos));
  }

  bool salvar = false;
  if (c.temConfig) {
    // Modo e saída manual não fazem parte da tela de configuração
    const Modo modo = cfg.modo;
    const Saida manual = cfg.saidaManual;
    cfg = c.config;
    cfg.modo = modo;
    cfg.saidaManual = manual;
    salvar = true;
  }
  if (c.temModo) {
    cfg.modo = c.modo;
    salvar = true;
  }
  if (c.temSaida) {
    cfg.saidaManual = c.saida;
    salvar = true;
  }
  if (c.silenciar) alarme::silenciar();
  if (c.temReserva) reservaDesejada = c.reserva;
  if (salvar) salvarConfig();

  if (c.temRtc) {
    relogio::ajustar(c.rtcEpochLocal);
    est.horaValida = true;
    est.epochLocal = relogio::agora();
    ultimoSlotHistorico = 0;
  }
  if (c.reiniciar) {
    historico::gravarPendentes();
    alarme::periodico(agoraMs, true);
    salvarContadores();
    Serial.println("# reiniciando a pedido do aplicativo");
    Serial.flush();
    delay(300);  // deixa a resposta HTTP sair
    ESP.restart();
  }

  atualizarFase();
  est.alarme = alarme::estado();
  decidir();
  redesenhar = true;
  publicar();
}

// ----------------------------------------------------------------------------
// Comandos pela serial (apenas no modo simulação, para testes de bancada)
//   d = falha no DS18B20 | h = falha no DHT22 | + / - = ambiente ±2 °C
// ----------------------------------------------------------------------------
static void tratarSerial() {
#if MODO_SIMULACAO
  while (Serial.available() > 0) {
    const int ch = Serial.read();
    if (ch == 'd') {
      sensores::alternarFalhaDs();
      Serial.println("# simulacao: falha do DS18B20 alternada");
    } else if (ch == 'h') {
      sensores::alternarFalhaDht();
      Serial.println("# simulacao: falha do DHT22 alternada");
    } else if (ch == '+' || ch == '-') {
      sensores::ajustarAmbiente(ch == '+' ? 2.0f : -2.0f);
      Serial.printf("# simulacao: ambiente = %.1f C\n", sensores::ambiente());
    }
  }
#endif
}

// ----------------------------------------------------------------------------
void setup() {
  // 1) Antes de qualquer outra coisa: todos os relés DESLIGADOS
  saidas::iniciarDesligado();

  Serial.begin(115200);
  iniciarWatchdog();
  Serial.println();
  Serial.println("# AviControl " FIRMWARE_VERSAO);
#if MODO_SIMULACAO
  Serial.println("# MODO SIMULACAO ATIVO (d, h, +, -)");
#endif

  compartilhado::iniciar();
  est = EstadoSistema{};
  est.simulacao = MODO_SIMULACAO != 0;

  // 2) Configuração salva (volta exatamente como estava)
  armazenamento::iniciar();
  if (!armazenamento::carregarConfig(cfg)) {
    Serial.println("# configuracao padrao");
    cfg = configuracaoPadrao();
    salvarConfig();
  }
  ContadorRele cont[NUM_RELES] = {};
  armazenamento::carregarContadores(cont, NUM_RELES);
  saidas::definirContadores(cont);
  ultimaSemanaSalva = armazenamento::carregarUltimaSemana();
  est.semana = ultimaSemanaSalva;

  // 3) Periféricos
  botaoModo.iniciar();
  botaoSelecao.iniciar();
  Wire.begin(PINO_SDA, PINO_SCL);
  Wire.setClock(400000);
  if (!relogio::iniciar()) Serial.println("# RTC DS3231 nao encontrado");
  if (!display::iniciar()) Serial.println("# OLED nao encontrado");
  sensores::iniciar();
  esp_task_wdt_reset();

  // 4) Arquivos: histórico e alarmes
  if (!LittleFS.begin(true)) Serial.println("# falha ao montar o LittleFS");
  historico::iniciar();
  alarme::iniciar();
  esp_task_wdt_reset();

  // 5) Rede, Bluetooth e aplicativo (independentes do controle)
  api::iniciar();
  web::iniciar(cfg);
  esp_task_wdt_reset();
  ble::iniciar();
  esp_task_wdt_reset();

  ultimoCicloMs = millis() - INTERVALO_CICLO_MS;  // primeiro ciclo imediato
  ultimoSalvarContadoresMs = millis();
}

void loop() {
  esp_task_wdt_reset();
  const uint32_t agora = millis();

  tratarBotoes(agora);
  tratarComandosWeb(agora);
  tratarSerial();

  if (agora - ultimoCicloMs >= INTERVALO_CICLO_MS) {
    ultimoCicloMs = agora;
    cicloControle(agora);
  }

  // Relés (trocas que aguardavam os 30 s acontecem aqui) e buzzer
  saidas::aplicar(est.saidaDesejada, reservaDesejada, agora);
  alarme::atualizarBuzzer(agora);

  if (redesenhar) {
    redesenhar = false;
    est.saidaAtual = saidas::atual();
    display::desenhar(est, cfg.modo);
  }

  // Tarefas periódicas de gravação
  alarme::periodico(agora);
  if (agora - ultimoSalvarContadoresMs >= INTERVALO_SALVAR_CONTADORES_MS) {
    ultimoSalvarContadoresMs = agora;
    salvarContadores();
  }
  web::atualizar(agora);

  delay(5);  // cede tempo às outras tarefas (curto, não atrapalha o controle)
}
