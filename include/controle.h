// =============================================================================
// controle.h - lógica de decisão do AviControl (funções PURAS)
// =============================================================================
// Este módulo não usa Arduino nem hardware: só C++ padrão. Por isso ele é
// compilado e testado no computador (pio test -e native).
// =============================================================================
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace avi {

// ----------------------------------------------------------------------------
// Constantes
// ----------------------------------------------------------------------------
constexpr float TEMP_MIN_PLAUSIVEL = -20.0f;  // abaixo disso: leitura absurda
constexpr float TEMP_MAX_PLAUSIVEL = 80.0f;   // acima disso: leitura absurda
constexpr float DS18B20_DESCONECTADO = -127.0f;
constexpr uint16_t MINUTOS_DIA = 1440;
constexpr uint8_t SEMANAS_FRANGO = 6;

// ----------------------------------------------------------------------------
// Tipos
// ----------------------------------------------------------------------------
enum class Modo : uint8_t { AUTOMATICO = 0, MANUAL = 1, MONITORAMENTO = 2 };
enum class Saida : uint8_t { DESLIGADA = 0, QUENTE = 1, FRIA = 2, QUENTE_FRIA = 3 };
// FRANGO: frango de corte | POEDEIRA: poedeira em produção |
// CRIA: pintinhas de postura na fase de cria (1ª a 6ª semana)
enum class Fase : uint8_t { FRANGO = 0, POEDEIRA = 1, CRIA = 2 };
enum class EstadoTermico : uint8_t { NORMAL = 0, AQUECENDO = 1, ESFRIANDO = 2 };
enum class FonteTemp : uint8_t { NENHUMA = 0, DS18B20 = 1, DHT22 = 2, SIMULADA = 3 };
enum class TipoAlarme : uint8_t { NENHUM = 0, TEMP_BAIXA = 1, TEMP_ALTA = 2, SENSOR = 3 };

// Por que a saída automática é a que é (exibido no aplicativo)
enum class Motivo : uint8_t {
  MANUAL = 0,          // modo manual
  MONITORAMENTO,       // modo monitoramento (lâmpadas apagadas)
  HORARIO_TRANSICAO,   // primeiros/últimos minutos do programa de luz
  HORARIO,             // dentro do programa de luz
  ESCURO,              // fora do programa de luz, regra 24 h desligada
  FORA_HORARIO_24H,    // fora do programa, regra 24 h mantém QUENTE
  AQUECENDO,           // abaixo da faixa (histerese)
  ESFRIANDO,           // acima da faixa (histerese)
  SEM_SENSOR,          // sem leitura válida de temperatura
  SEM_HORA             // relógio sem hora válida
};

struct Faixa {
  float min;
  float max;
};

// Horário em minutos desde 00:00 (0..1439)
struct Horario {
  uint16_t liga;
  uint16_t desliga;
};

enum IndiceHorario : uint8_t {
  HOR_FRANGO_SEM1 = 0,
  HOR_FRANGO_SEM2_6 = 1,
  HOR_POEDEIRA = 2,
  HOR_CRIA_SEM1 = 3,
  HOR_CRIA_SEM2_6 = 4,
  NUM_HORARIOS = 5
};

// Configuração usada pela lógica de controle
struct ConfigControle {
  Fase fase;
  uint8_t semanaFixa;      // 0 = automática (pela data de alojamento); 1..6 = fixa
  int32_t diaAlojamento;   // dias desde 01/01/1970 (hora local); 0 = não definido
  Horario horarios[NUM_HORARIOS];
  uint16_t transicaoMin;   // minutos de QUENTE no início e no fim do período
  bool luz24h;             // regra "luz 24 h pela temperatura"
  float histerese;         // °C
  Faixa faixaPoedeira;     // limites definidos pelo usuário
};

ConfigControle configPadrao();

// ----------------------------------------------------------------------------
// Datas e horas (hora local guardada como "epoch local")
// ----------------------------------------------------------------------------
int32_t diasDesdeEpoch(int ano, unsigned mes, unsigned dia);
void dataDeDias(int32_t dias, int& ano, unsigned& mes, unsigned& dia);
bool dataValida(int ano, unsigned mes, unsigned dia);
bool lerDataIso(const char* texto, int32_t& dias);     // "AAAA-MM-DD"
void formatarDataIso(int32_t dias, char* destino);      // destino >= 11 bytes
inline uint16_t minutoDoDia(uint32_t epochLocal) { return (uint16_t)((epochLocal % 86400UL) / 60UL); }
inline int32_t diaDoEpoch(uint32_t epochLocal) { return (int32_t)(epochLocal / 86400UL); }

// ----------------------------------------------------------------------------
// Fase do lote, faixa de temperatura e programa de luz
// ----------------------------------------------------------------------------
uint8_t semanaDoLote(int32_t diaHoje, int32_t diaAlojamento, uint8_t semanaFixa);
Faixa faixaFrango(uint8_t semana);  // Tabela 1 (também usada na cria)
Faixa faixaAlvo(const ConfigControle& c, uint8_t semana);
Horario horarioAtivo(const ConfigControle& c, uint8_t semana);
bool dentroDoHorario(uint16_t minuto, Horario h);
Saida saidaHorario(uint16_t minuto, Horario h, uint16_t transicaoMin);

// ----------------------------------------------------------------------------
// Histerese e decisão do modo automático
// ----------------------------------------------------------------------------
float alvoAquecimento(Faixa f, float h);   // min(alto, baixo + H)
float alvoResfriamento(Faixa f, float h);  // max(baixo, alto - H)
EstadoTermico atualizarHisterese(EstadoTermico atual, float temp, Faixa f, float h);

struct EntradaAuto {
  bool horaValida;
  uint16_t minuto;
  Horario horario;
  uint16_t transicaoMin;
  bool luz24h;
  bool tempValida;
  float temp;
  Faixa faixa;
  float histerese;
  EstadoTermico estadoAnterior;
};

struct DecisaoAuto {
  Saida saida;
  EstadoTermico estado;
  Motivo motivo;
};

DecisaoAuto decidirAutomatico(const EntradaAuto& e);
Saida decidirSaida(Modo modo, Saida saidaManual, Saida saidaAutomatica);
Motivo motivoFinal(Modo modo, Motivo motivoAutomatico);

// ----------------------------------------------------------------------------
// Sensores
// ----------------------------------------------------------------------------
struct LeituraTemp {
  bool valida;
  float valor;
  FonteTemp fonte;
};

bool temperaturaPlausivel(float t);
LeituraTemp escolherTemperatura(bool dsOk, float ds, bool dhtOk, float dht);

class MediaMovel {
 public:
  static constexpr uint8_t N = 5;  // 5 leituras x 2 s = 10 s
  void limpar() { n_ = 0; pos_ = 0; }
  float adicionar(float v);
  uint8_t quantidade() const { return n_; }

 private:
  float buf_[N] = {0};
  uint8_t n_ = 0;
  uint8_t pos_ = 0;
};

// Aplica a média móvel e zera o filtro quando o sensor em uso muda
struct FiltroTemperatura {
  MediaMovel media;
  FonteTemp ultimaFonte = FonteTemp::NENHUMA;
  LeituraTemp aplicar(LeituraTemp l);
};

// ----------------------------------------------------------------------------
// Alarme
// ----------------------------------------------------------------------------
struct EstadoAlarme {
  TipoAlarme tipo = TipoAlarme::NENHUM;
  bool silenciado = false;
};

TipoAlarme classificarAlarme(bool tempValida, float temp, Faixa f);
void atualizarAlarme(EstadoAlarme& a, bool tempValida, float temp, Faixa f);
inline bool alarmeAtivo(const EstadoAlarme& a) { return a.tipo != TipoAlarme::NENHUM; }
bool silenciarAlarme(EstadoAlarme& a);  // true se havia som para silenciar
bool buzzerDeveTocar(const EstadoAlarme& a, uint32_t msDesdeInicio);

// ----------------------------------------------------------------------------
// Relés
// ----------------------------------------------------------------------------
struct EstadoRele {
  bool ligado = false;
  bool jaTrocou = false;       // a primeira troca após o boot é imediata
  uint32_t ultimaTrocaMs = 0;
};

// Retorna true se o relé mudou de estado agora
bool atualizarRele(EstadoRele& r, bool desejado, uint32_t agoraMs, uint32_t intervaloMinMs);
inline bool saidaTemQuente(Saida s) { return s == Saida::QUENTE || s == Saida::QUENTE_FRIA; }
inline bool saidaTemFria(Saida s) { return s == Saida::FRIA || s == Saida::QUENTE_FRIA; }
Saida saidaDeReles(bool quente, bool fria);
Saida proximaSaidaManual(Saida s);
Modo proximoModo(Modo m);

// ----------------------------------------------------------------------------
// Simulação e consumo
// ----------------------------------------------------------------------------
float simularTemperatura(float t, bool quente, bool fria, float dtSeg, float ambiente);
float simularUmidade(float t);
inline float energiaKWh(float potenciaW, float horas) { return potenciaW * horas / 1000.0f; }

// ----------------------------------------------------------------------------
// Validação (retorna nullptr se OK ou a mensagem de erro)
// ----------------------------------------------------------------------------
const char* validarConfig(const ConfigControle& c);
const char* validarSenhaAp(const char* s);
const char* validarSenhaApp(const char* s);
const char* validarSsid(const char* s);
const char* validarSenhaSta(const char* s);
const char* validarPotencia(float w);

// ----------------------------------------------------------------------------
// Textos (sem acento, iguais aos da serial)
// ----------------------------------------------------------------------------
const char* nomeModo(Modo m);
const char* nomeSaida(Saida s);
const char* nomeFase(Fase f);
const char* nomeFonte(FonteTemp f);
const char* nomeAlarme(TipoAlarme t);
const char* nomeEstadoTermico(EstadoTermico e);
bool modoDeTexto(const char* t, Modo& m);
bool saidaDeTexto(const char* t, Saida& s);
bool faseDeTexto(const char* t, Fase& f);
bool horaDeTexto(const char* t, uint16_t& minutos);    // "HH:MM"
void formatarHora(uint16_t minutos, char* destino);    // destino >= 6 bytes

}  // namespace avi
