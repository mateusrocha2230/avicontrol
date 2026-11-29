// =============================================================================
// estado.h - estruturas de configuração e de estado, e a área compartilhada
// entre o laço de controle (dono das decisões) e o servidor web.
// =============================================================================
// Regra de ouro: quem decide é o laço de controle. O servidor web apenas
//   - lê uma CÓPIA do estado publicada a cada ciclo; e
//   - deixa COMANDOS pendentes, que o laço aplica quando puder.
// Assim, nenhuma rotina da web consegue travar o controle.
// =============================================================================
#pragma once

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "controle.h"

// v1: 3 horários | v2: + horários da fase de cria (a v1 é convertida ao ler)
constexpr uint16_t CONFIG_VERSAO = 2;

// Tudo o que é persistido na flash (Preferences)
struct Configuracao {
  uint16_t versao;
  avi::ConfigControle ctrl;
  avi::Modo modo;
  avi::Saida saidaManual;
  float potLampadaQuenteW;  // potência de CADA halógena
  float potLampadaFriaW;    // potência de CADA LED
  char apSenha[64];
  char staSsid[33];
  char staSenha[64];
  char appSenha[33];
};

Configuracao configuracaoPadrao();

enum IndiceRele : uint8_t { RELE_QUENTE = 0, RELE_FRIA = 1, RELE_RESERVA = 2, NUM_RELES = 3 };

struct ContadorRele {
  uint32_t acionamentos;
  uint32_t segundosLigado;
};

// Estado de execução (publicado a cada ciclo)
struct EstadoSistema {
  uint32_t epochLocal;
  bool horaValida;
  bool rtcPresente;
  float tempRtc;
  avi::LeituraTemp temp;     // temperatura usada no controle (filtrada)
  bool dsOk;
  float tempDs;
  bool dhtOk;
  float tempDht;
  bool umidValida;
  float umidade;
  uint8_t semana;
  avi::Faixa faixa;
  avi::Horario horario;
  avi::EstadoTermico estadoTermico;
  avi::Motivo motivo;
  avi::Saida saidaDesejada;
  avi::Saida saidaAtual;     // estado real dos relés (após a proteção de 30 s)
  bool reservaDesejada;
  bool reservaLigada;
  avi::EstadoAlarme alarme;
  ContadorRele contadores[NUM_RELES];
  uint32_t uptimeS;
  bool simulacao;
};

// Pedidos feitos pelo aplicativo, aplicados pelo laço de controle
struct ComandosPendentes {
  bool temModo;
  avi::Modo modo;
  bool temSaida;
  avi::Saida saida;
  bool silenciar;
  bool temReserva;
  bool reserva;
  bool temConfig;
  Configuracao config;
  bool temRtc;
  uint32_t rtcEpochLocal;
  bool reiniciar;
};

namespace compartilhado {
void iniciar();
bool travar(uint32_t timeoutMs);
void destravar();
extern EstadoSistema estado;
extern Configuracao config;
extern ComandosPendentes comandos;
}  // namespace compartilhado

// Trava com tempo limite (libera sozinha ao sair do escopo)
class Trava {
 public:
  explicit Trava(uint32_t timeoutMs) : ok_(compartilhado::travar(timeoutMs)) {}
  ~Trava() {
    if (ok_) compartilhado::destravar();
  }
  bool ok() const { return ok_; }
  Trava(const Trava&) = delete;
  Trava& operator=(const Trava&) = delete;

 private:
  bool ok_;
};
