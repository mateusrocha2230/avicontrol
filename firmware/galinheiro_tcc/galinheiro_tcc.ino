/*
 * Controlador de iluminação e monitoramento de temperatura para galinheiro
 * Placa: ESP32 DevKit (ESP-WROOM-32, 30 pinos), programado na IDE Arduino
 *
 * Versão da bancada (dezembro de 2026):
 *   - Display LCD 16x2 com módulo I2C (PCF8574)   -> no lugar do OLED SSD1306
 *   - Relógio DS1302 (3 fios: CLK, DAT, RST)      -> no lugar do DS3231
 *   - Sensor DHT11 (módulo KY-015)                -> no lugar do DHT22
 *   - Relés de 1 canal separados, 5 V
 *   - Iluminação: 1 LED G4 12 V quente + 1 LED G4 12 V frio
 *
 * Bibliotecas (Gerenciador de Bibliotecas da IDE):
 *   OneWire, DallasTemperature, DHT sensor library (Adafruit),
 *   LiquidCrystal I2C (Frank de Brabander), Rtc by Makuna
 *
 * Versão unificada (17/12/2026):
 *   - painel novo em LittleFS + /api/estado (app do PC) + /simples
 *   - temperatura máxima por semana editável em /config (salva na memória)
 *   - leitura do DS18B20 sem bloquear o loop; buzzer por tone()
 *   - acerto de data e hora (inclusive "usar hora do celular") e /silenciar
 */

#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>      // vem com o núcleo ESP32: guarda os arquivos do painel
#include <Preferences.h>
#include <Wire.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <DHT.h>
#include <LiquidCrystal_I2C.h>
#include <ThreeWire.h>
#include <RtcDS1302.h>

// ---------- Pinos ----------
#define PINO_DS18B20      4    // D4, com resistor de 4,7 kOhm ao 3V3
#define PINO_DHT          27   // D27, pino S do KY-015
#define PINO_RELE_QUENTE  26   // D26 -> IN do relé 1 (LED quente)
#define PINO_RELE_FRIA    25   // D25 -> IN do relé 2 (LED frio)
#define PINO_RELE_RESERVA 33   // D33 -> IN do relé 3 (reserva, opcional)
#define PINO_BOTAO_MODO   32   // D32, outro lado do botão no GND
#define PINO_BOTAO_SEL    14   // D14, outro lado do botão no GND
#define PINO_BUZZER       13   // D13 -> resistor de 1 kOhm -> base do BC547
#define PINO_RTC_DAT      19   // D19 -> DAT do DS1302
#define PINO_RTC_CLK      18   // D18 -> CLK do DS1302
#define PINO_RTC_RST      23   // D23 -> RST (ou CE) do DS1302
// LCD: SDA no D21, SCL no D22, VCC no VIN (5 V)

// Endereço do LCD: normalmente 0x27; alguns módulos usam 0x3F.
// O programa procura o endereço sozinho; este valor só é usado se nada for achado.
#define ENDERECO_LCD 0x27

// Relés com jumper em L acionam em nível baixo.
// Se o seu relé ligar quando deveria desligar, troque LOW e HIGH aqui.
#define RELE_LIGA    LOW
#define RELE_DESLIGA HIGH

// Lâmpada fria queimada: com 1, o relé da fria (D25) nunca liga. A saída FRIA
// continua existindo no painel e no LCD, só como demonstração.
// Volte para 0 quando trocar a lâmpada.
#define FRIA_SO_DEMONSTRACAO 1

const char* WIFI_NOME  = "Galinheiro-TCC";
const char* WIFI_SENHA = "ifrn2026";

enum Modo  { AUTOMATICO, MANUAL, MONITORAMENTO };
enum Saida { NENHUMA, QUENTE, FRIA, AMBAS };
enum Fase  { FRANGO, POSTURA };

struct Programa {
  uint16_t inicioLuz;   // minutos contados a partir de 00:00
  uint16_t fimLuz;
  uint16_t transicao;   // minutos de luz quente no começo e no fim do período
  float tempMin, tempMax;
};

// Faixa de conforto para frangos por semana de vida (ABREU, 2019).
// Na 6a semana a tabela indica 20 °C; foi usada tolerância de 1 °C.
// A mínima é fixa; a máxima (índice 1) pode ser alterada pelo painel e fica salva
// no Preferences ("max1" a "max6"). Valores de fábrica em MAX_FRANGO_PADRAO.
float faixaFrango[6][2] = {
  {32, 35}, {29, 32}, {26, 29}, {23, 26}, {20, 23}, {19, 21}
};
const float MAX_FRANGO_PADRAO[6] = {35, 32, 29, 26, 23, 21};
const float MAX_POSTURA_PADRAO = 28;
const float LIMITE_TEMP_MIN = 10, LIMITE_TEMP_MAX = 45;  // faixa aceita para a máxima

const char* NOME_MODO[]  = {"AUTOMATICO", "MANUAL", "MONITORAMENTO"};
const char* NOME_SAIDA[] = {"DESLIGADA", "QUENTE", "FRIA", "QUENTE+FRIA"};
// Versões curtas para caber nas 16 colunas do LCD
const char* MODO_LCD[]   = {"AUTO", "MAN ", "MON "};
const char* SAIDA_LCD[]  = {"DESL", "QUENTE", "FRIA", "AMBAS"};

// ---------- Objetos ----------
OneWire barramento(PINO_DS18B20);
DallasTemperature ds18b20(&barramento);
DHT dht(PINO_DHT, DHT11);
LiquidCrystal_I2C *lcd = nullptr;  // criado no setup(), depois de achar o endereço
ThreeWire fioRtc(PINO_RTC_DAT, PINO_RTC_CLK, PINO_RTC_RST);  // DAT, CLK, RST
RtcDS1302<ThreeWire> relogio(fioRtc);
WebServer servidor(80);
Preferences memoria;

// ---------- Estado ----------
Modo  modo = AUTOMATICO;
Saida saidaManual = NENHUMA;
Saida saidaAtual = NENHUMA;
Fase  fase = FRANGO;
uint8_t semanaLote = 1;       // 1 a 6, usado na fase FRANGO
float tempPostMin = 20.0;     // ponto de partida para testes; ajustar
float tempPostMax = MAX_POSTURA_PADRAO;  // alterável pelo painel ("maxPost")
float temperatura = NAN, umidade = NAN;
bool sensorDsOk = false, alarme = false, silenciado = false;
unsigned long ultimaLeitura = 0;
uint8_t ciclo = 0;            // alterna a segunda linha do LCD
char lcdL1[17] = "", lcdL2[17] = "";  // cópia do texto do LCD para o painel
bool arquivosOk = false;      // LittleFS montado (painel gravado na memória)

// ---------- Programa de luz ----------
Programa programaAtual() {
  Programa p;
  if (fase == FRANGO) {
    if (semanaLote <= 1) { p.inicioLuz = 30; p.fimLuz = 23 * 60 + 30; }  // 23 h de luz
    else { p.inicioLuz = 4 * 60; p.fimLuz = 22 * 60; }                   // 18 h de luz
    uint8_t i = constrain(semanaLote, 1, 6) - 1;
    p.tempMin = faixaFrango[i][0];
    p.tempMax = faixaFrango[i][1];
  } else {
    p.inicioLuz = 4 * 60; p.fimLuz = 20 * 60;                           // 16 h de luz
    p.tempMin = tempPostMin;
    p.tempMax = tempPostMax;
  }
  p.transicao = 30;
  return p;
}

bool noIntervalo(uint16_t m, uint16_t a, uint16_t b) {
  if (a <= b) return m >= a && m < b;
  return m >= a || m < b;  // intervalo que passa da meia-noite
}

// LED quente nos primeiros e últimos 30 min do período de luz, LED frio no meio
Saida saidaAutomatica(uint16_t m) {
  Programa p = programaAtual();
  if (!noIntervalo(m, p.inicioLuz, p.fimLuz)) return NENHUMA;
  uint16_t fimAmanhecer  = (p.inicioLuz + p.transicao) % 1440;
  uint16_t inicioEntardec = (p.fimLuz + 1440 - p.transicao) % 1440;
  if (noIntervalo(m, p.inicioLuz, fimAmanhecer) ||
      noIntervalo(m, inicioEntardec, p.fimLuz)) return QUENTE;
  return FRIA;
}

void aplicarSaida(Saida s) {
  digitalWrite(PINO_RELE_QUENTE, (s == QUENTE || s == AMBAS) ? RELE_LIGA : RELE_DESLIGA);
  bool fria = !FRIA_SO_DEMONSTRACAO && (s == FRIA || s == AMBAS);
  digitalWrite(PINO_RELE_FRIA, fria ? RELE_LIGA : RELE_DESLIGA);
  saidaAtual = s;
}

// ---------- Sensores ----------
void lerSensores() {
  // Lê a conversão pedida no ciclo anterior e já pede a próxima (sem bloquear o loop)
  float tDs = ds18b20.getTempCByIndex(0);
  ds18b20.requestTemperatures();
  sensorDsOk = (tDs != DEVICE_DISCONNECTED_C);

  float h  = dht.readHumidity();
  float tD = dht.readTemperature();
  umidade = isnan(h) ? NAN : h;

  if (sensorDsOk) temperatura = tDs;          // sensor principal
  else if (!isnan(tD)) temperatura = tD;      // reserva (DHT11, ±2 °C)
  else temperatura = NAN;
}

void verificarAlarme() {
  Programa p = programaAtual();
  bool fora = isnan(temperatura) || temperatura < p.tempMin || temperatura > p.tempMax;
  if (!fora) silenciado = false;  // voltou ao normal: rearma o aviso
  alarme = fora;
}

void tocarBuzzer() {
  bool apito = alarme && !silenciado && (millis() % 2000 < 200);
  static bool tocando = false;
  if (apito == tocando) return;  // só mexe no buzzer quando o estado muda
  tocando = apito;
  if (apito) tone(PINO_BUZZER, 2000);
  else noTone(PINO_BUZZER);
}

// Aplica a saída do modo atual. Chamada no loop e logo depois de cada comando,
// para o relé e o estado mudarem na hora (sem esperar o próximo ciclo de 2 s).
void atualizarSaida(uint16_t minutos) {
  if (modo == AUTOMATICO) aplicarSaida(saidaAutomatica(minutos));
  else if (modo == MANUAL) aplicarSaida(saidaManual);
  else aplicarSaida(NENHUMA);
}

// ---------- Relógio DS1302 ----------
uint16_t minutosDoDia(const RtcDateTime &t) {
  return t.Hour() * 60 + t.Minute();
}

void iniciarRelogio() {
  relogio.Begin();
  RtcDateTime compilado(__DATE__, __TIME__);
  if (relogio.GetIsWriteProtected()) relogio.SetIsWriteProtected(false);
  if (!relogio.GetIsRunning()) relogio.SetIsRunning(true);
  // Se a bateria acabou ou é a primeira vez, usa a hora em que o código foi compilado
  if (!relogio.IsDateTimeValid() || relogio.GetDateTime() < compilado) {
    Serial.println("RTC sem hora valida: ajustando para a hora da compilacao");
    relogio.SetDateTime(compilado);
  }
}

void atualizarSaidaAgora() {
  atualizarSaida(minutosDoDia(relogio.GetDateTime()));
}

// ---------- Botões (com filtro de repique) ----------
bool apertou(uint8_t pino, bool &anterior, unsigned long &tempo) {
  bool atual = digitalRead(pino) == LOW;
  bool evento = false;
  if (atual != anterior && millis() - tempo > 50) {
    tempo = millis();
    if (atual) evento = true;
    anterior = atual;
  }
  return evento;
}

void tratarBotoes() {
  static bool antModo = false, antSel = false;
  static unsigned long tModo = 0, tSel = 0;
  if (apertou(PINO_BOTAO_MODO, antModo, tModo)) {
    modo = (Modo)((modo + 1) % 3);
    memoria.putUChar("modo", modo);
    atualizarSaidaAgora();
  }
  if (apertou(PINO_BOTAO_SEL, antSel, tSel)) {
    if (alarme && !silenciado) silenciado = true;  // primeiro silencia o alarme
    else if (modo == MANUAL) {
      saidaManual = (Saida)((saidaManual + 1) % 4);
      memoria.putUChar("saida", saidaManual);
      atualizarSaidaAgora();
    }
  }
}

// ---------- Display LCD 16x2 ----------
// Escreve a linha inteira com espaços no fim, sem lcd.clear(), para não piscar
void escreverLinha(uint8_t linha, const char* texto) {
  char buf[17];
  snprintf(buf, sizeof(buf), "%-16s", texto);
  lcd->setCursor(0, linha);
  lcd->print(buf);
}

void atualizarTela(const RtcDateTime &agora) {
  char l1[17], l2[17], temp[7];

  if (isnan(temperatura)) snprintf(temp, sizeof(temp), "--.-C");
  else snprintf(temp, sizeof(temp), "%4.1fC", temperatura);
  // Linha 1: "14:32 AUTO 27.3C"
  snprintf(l1, sizeof(l1), "%02u:%02u %s %s", agora.Hour(), agora.Minute(),
           MODO_LCD[modo], temp);

  // Linha 2: com alarme, alterna entre o aviso e o estado normal a cada 2 s
  ciclo++;
  if (alarme && (ciclo % 2 == 0)) {
    snprintf(l2, sizeof(l2), "%s", isnan(temperatura) ? "ALERTA: SENSOR"
                                   : (silenciado ? "ALERTA (MUDO)" : "ALERTA: TEMP"));
  } else if (isnan(umidade)) {
    snprintf(l2, sizeof(l2), "UR --%% %s", SAIDA_LCD[saidaAtual]);
  } else {
    snprintf(l2, sizeof(l2), "UR %2.0f%% %s", umidade, SAIDA_LCD[saidaAtual]);
  }

  memcpy(lcdL1, l1, sizeof(lcdL1));
  memcpy(lcdL2, l2, sizeof(lcdL2));
  escreverLinha(0, l1);
  escreverLinha(1, l2);
}

// ---------- Temperatura máxima por semana ----------
void carregarMaximas() {
  for (int i = 0; i < 6; i++) {
    char chave[6];
    snprintf(chave, sizeof(chave), "max%d", i + 1);
    float v = memoria.getFloat(chave, MAX_FRANGO_PADRAO[i]);
    // ignora valor gravado fora da faixa válida
    faixaFrango[i][1] = (v >= LIMITE_TEMP_MIN && v <= LIMITE_TEMP_MAX && v > faixaFrango[i][0])
                        ? v : MAX_FRANGO_PADRAO[i];
  }
  float v = memoria.getFloat("maxPost", MAX_POSTURA_PADRAO);
  tempPostMax = (v >= LIMITE_TEMP_MIN && v <= LIMITE_TEMP_MAX && v > tempPostMin)
                ? v : MAX_POSTURA_PADRAO;
}

// Aceita ponto ou vírgula. Devolve false se não for um número.
bool lerDecimal(const String &texto, float &valor) {
  String s = texto;
  s.trim();
  s.replace(',', '.');
  if (s.length() == 0 || s.length() > 6) return false;
  bool ponto = false, digito = false;
  for (unsigned int i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '.' && !ponto) ponto = true;
    else if (isDigit(c)) digito = true;
    else return false;
  }
  if (!digito) return false;
  valor = s.toFloat();
  return true;
}

void voltarConfig(bool ok) {
  if (servidor.arg("json") == "1") {
    if (ok) servidor.send(200, "application/json", "{\"ok\":true}");
    else servidor.send(400, "application/json", "{\"ok\":false,\"erro\":\"valor invalido\"}");
    return;
  }
  servidor.sendHeader("Location", ok ? "/config?ok=1" : "/config?erro=1");
  servidor.send(303);
}

// GET /limites?m1=35&...&m6=21&mp=28 : valida tudo antes de salvar (ou não salva nada)
void salvarLimites() {
  float novo[7];  // 0 a 5 = semanas 1 a 6; 6 = postura
  for (int i = 0; i < 7; i++) {
    char nome[4];
    if (i < 6) snprintf(nome, sizeof(nome), "m%d", i + 1);
    else strcpy(nome, "mp");
    float minima = (i < 6) ? faixaFrango[i][0] : tempPostMin;
    novo[i] = (i < 6) ? faixaFrango[i][1] : tempPostMax;  // ausente: mantém o atual
    if (!servidor.hasArg(nome)) continue;
    if (!lerDecimal(servidor.arg(nome), novo[i]) ||
        novo[i] < LIMITE_TEMP_MIN || novo[i] > LIMITE_TEMP_MAX || novo[i] <= minima) {
      voltarConfig(false);
      return;
    }
  }
  for (int i = 0; i < 6; i++) {
    char chave[6];
    snprintf(chave, sizeof(chave), "max%d", i + 1);
    faixaFrango[i][1] = novo[i];
    memoria.putFloat(chave, novo[i]);
  }
  tempPostMax = novo[6];
  memoria.putFloat("maxPost", tempPostMax);
  voltarConfig(true);
}

void restaurarPadrao() {
  for (int i = 0; i < 6; i++) {
    char chave[6];
    snprintf(chave, sizeof(chave), "max%d", i + 1);
    faixaFrango[i][1] = MAX_FRANGO_PADRAO[i];
    memoria.putFloat(chave, MAX_FRANGO_PADRAO[i]);
  }
  tempPostMax = MAX_POSTURA_PADRAO;
  memoria.putFloat("maxPost", tempPostMax);
  voltarConfig(true);
}

// GET /config : formulário com os valores atuais (inputs m1..m6 e mp)
void paginaConfig() {
  String h = F("<!DOCTYPE html><html><head><meta charset='utf-8'>"
               "<meta name='viewport' content='width=device-width'><title>Limites</title></head>"
               "<body style='font-family:sans-serif;max-width:420px;margin:auto'>"
               "<h2>Temperatura m&aacute;xima</h2>");
  if (servidor.hasArg("ok")) h += "<p style='color:green'>Salvo.</p>";
  if (servidor.hasArg("erro")) h += "<p style='color:red'>Valor inv&aacute;lido (10 a 45 &deg;C e maior que a m&iacute;nima).</p>";
  h += "<form action='/limites'>";
  for (int i = 0; i < 7; i++) {
    float minima = (i < 6) ? faixaFrango[i][0] : tempPostMin;
    float maxima = (i < 6) ? faixaFrango[i][1] : tempPostMax;
    h += (i < 6) ? "<p>Semana " + String(i + 1) : String("<p>Postura");
    h += " (m&iacute;n. " + String(minima, 0) + "): <input name='";
    h += (i < 6) ? "m" + String(i + 1) : String("mp");
    h += "' value='" + String(maxima, 1) + "' size='4' inputmode='decimal'> &deg;C</p>";
  }
  h += "<button>Salvar</button></form>"
       "<p><a href='/padrao'>Restaurar padr&atilde;o</a> | <a href='/simples'>Voltar</a></p>"
       "</body></html>";
  servidor.send(200, "text/html", h);
}

// ---------- Painel web ----------
void paginaInicial() {
  Programa p = programaAtual();
  RtcDateTime agora = relogio.GetDateTime();
  char hora[20];
  snprintf(hora, sizeof(hora), "%02u/%02u/%04u %02u:%02u", agora.Day(), agora.Month(),
           agora.Year(), agora.Hour(), agora.Minute());

  String h = F("<!DOCTYPE html><html><head><meta charset='utf-8'>"
               "<meta name='viewport' content='width=device-width'>"
               "<meta http-equiv='refresh' content='5'><title>Galinheiro</title></head>"
               "<body style='font-family:sans-serif;max-width:420px;margin:auto'>");
  h += "<h2>Galinheiro</h2>";
  h += "<p>Data/hora: " + String(hora) + "</p>";
  h += "<p>Temperatura: " + (isnan(temperatura) ? String("--") : String(temperatura, 1)) + " &deg;C";
  h += sensorDsOk ? " (DS18B20)" : (isnan(temperatura) ? "" : " (DHT11, reserva)");
  h += "</p>";
  h += "<p>Umidade: " + (isnan(umidade) ? String("--") : String(umidade, 0)) + " %</p>";
  h += "<p>Faixa da fase: " + String(p.tempMin, 0) + " a " + String(p.tempMax, 0) + " &deg;C</p>";
  h += "<p>Modo: <b>" + String(NOME_MODO[modo]) + "</b> | Luz: <b>" + String(NOME_SAIDA[saidaAtual]) + "</b></p>";
  if (alarme) {
    h += isnan(temperatura) ? "<p style='color:red'><b>Falha nos sensores</b>"
                            : "<p style='color:red'><b>Temperatura fora da faixa</b>";
    h += silenciado ? " (som silenciado)</p>" : " <a href='/silenciar'>Silenciar</a></p>";
  }
  h += "<p>Modo: <a href='/modo?m=0'>Auto</a> | <a href='/modo?m=1'>Manual</a> | <a href='/modo?m=2'>Monitor</a></p>";
  h += "<p>Saida manual: <a href='/saida?s=0'>Desl.</a> | <a href='/saida?s=1'>Quente</a> | "
       "<a href='/saida?s=2'>Fria</a> | <a href='/saida?s=3'>Ambas</a></p>";
  h += "<p>Fase: <a href='/fase?f=1'>Postura</a> | Frango semana ";
  for (int s = 1; s <= 6; s++) h += "<a href='/fase?f=0&sem=" + String(s) + "'>" + String(s) + "</a> ";
  h += "</p>";
  h += "<form action='/hora'>Acertar hora: <input name='h' size='2' inputmode='numeric'>:"
       "<input name='min' size='2' inputmode='numeric'> <button>OK</button></form>";
  // Copia data e hora do celular para o relógio (corrige o desvio do DS1302)
  h += "<p><button onclick=\"var d=new Date();location='/hora?a='+d.getFullYear()+'&mes='+(d.getMonth()+1)"
       "+'&d='+d.getDate()+'&h='+d.getHours()+'&min='+d.getMinutes()+'&s='+d.getSeconds()\">"
       "Usar hora do celular</button></p>";
  h += "<p><a href='/config'>Limites de temperatura</a></p>";
  h += "</body></html>";
  servidor.send(200, "text/html", h);
}

void voltar() { servidor.sendHeader("Location", "/"); servidor.send(303); }

// Com ?json=1 (painel novo) responde em JSON; sem ele, volta para a página
void responder() {
  if (servidor.arg("json") == "1") servidor.send(200, "application/json", "{\"ok\":true}");
  else voltar();
}

void responderErro(const char* erro) {
  char buf[96];
  snprintf(buf, sizeof(buf), "{\"ok\":false,\"erro\":\"%s\"}", erro);
  servidor.send(400, "application/json", buf);
}

// Lê um parâmetro de 1 ou 2 dígitos. Devolve false se faltar ou não for número.
bool lerNumero(const char* nome, int &valor) {
  if (!servidor.hasArg(nome)) return false;
  String s = servidor.arg(nome);
  if (s.length() == 0 || s.length() > 2) return false;
  for (unsigned int i = 0; i < s.length(); i++) if (!isDigit(s[i])) return false;
  valor = s.toInt();
  return true;
}

// ---------- API para o painel: GET /api/estado ----------
void enviarEstado() {
  Programa p = programaAtual();
  RtcDateTime agora = relogio.GetDateTime();

  char temp[12], umid[8];
  if (isnan(temperatura)) strcpy(temp, "null");
  else snprintf(temp, sizeof(temp), "%.2f", temperatura);
  if (isnan(umidade)) strcpy(umid, "null");
  else snprintf(umid, sizeof(umid), "%.0f", umidade);

  const char* fonte = sensorDsOk ? "DS18B20" : (isnan(temperatura) ? "NENHUMA" : "DHT11");
  const char* tipo = "NENHUM";
  if (alarme) {
    if (isnan(temperatura)) tipo = "SENSOR";
    else if (temperatura < p.tempMin) tipo = "TEMP_BAIXA";
    else tipo = "TEMP_ALTA";
  }

  char json[768];
  snprintf(json, sizeof(json),
    "{\"versao\":\"2.0\","
    "\"hora\":\"%02u:%02u\",\"data\":\"%02u/%02u/%04u\",\"horaValida\":%s,"
    "\"modo\":\"%s\",\"saidaAtual\":\"%s\",\"saidaManual\":\"%s\","
    "\"fase\":\"%s\",\"semana\":%u,"
    "\"temperatura\":%s,\"umidade\":%s,\"fonte\":\"%s\","
    "\"faixa\":{\"min\":%g,\"max\":%g},"
    "\"programa\":{\"inicio\":\"%02u:%02u\",\"fim\":\"%02u:%02u\",\"transicao\":%u},"
    "\"alarme\":{\"ativo\":%s,\"tipo\":\"%s\",\"silenciado\":%s},"
    "\"friaDemonstracao\":%s,"
    "\"lcd\":[\"%s\",\"%s\"]}",
    agora.Hour(), agora.Minute(), agora.Day(), agora.Month(), agora.Year(),
    relogio.IsDateTimeValid() ? "true" : "false",
    NOME_MODO[modo], NOME_SAIDA[saidaAtual], NOME_SAIDA[saidaManual],
    fase == FRANGO ? "FRANGO" : "POSTURA", semanaLote,
    temp, umid, fonte,
    p.tempMin, p.tempMax,
    p.inicioLuz / 60, p.inicioLuz % 60, p.fimLuz / 60, p.fimLuz % 60, p.transicao,
    alarme ? "true" : "false", tipo, silenciado ? "true" : "false",
    FRIA_SO_DEMONSTRACAO ? "true" : "false",
    lcdL1, lcdL2);

  servidor.sendHeader("Cache-Control", "no-store");
  servidor.send(200, "application/json", json);
}

// ---------- Arquivos do painel (LittleFS, gravados em .gz) ----------
const char* tipoArquivo(const String &caminho) {
  if (caminho.endsWith(".html")) return "text/html";
  if (caminho.endsWith(".js"))   return "application/javascript";
  if (caminho.endsWith(".css"))  return "text/css";
  if (caminho.endsWith(".svg"))  return "image/svg+xml";
  if (caminho.endsWith(".png"))  return "image/png";
  if (caminho.endsWith(".ico"))  return "image/x-icon";
  return "application/octet-stream";
}

// Envia caminho + ".gz" (o streamFile acrescenta Content-Encoding: gzip).
// Devolve false se o arquivo não estiver gravado.
bool enviarArquivo(const String &caminho, const char* cache) {
  String gz = caminho + ".gz";
  if (!arquivosOk || gz.length() > 31 || !LittleFS.exists(gz)) return false;
  File f = LittleFS.open(gz, "r");
  if (!f) return false;
  servidor.sendHeader("Cache-Control", cache);
  servidor.streamFile(f, tipoArquivo(caminho));
  f.close();
  return true;
}

void configurarServidor() {
  // Painel novo, se estiver gravado no LittleFS; senão, a página simples
  servidor.on("/", [] {
    if (!enviarArquivo("/index.html", "no-cache")) paginaInicial();
  });
  servidor.on("/simples", paginaInicial);  // página simples, sempre disponível
  servidor.on("/api/estado", HTTP_GET, enviarEstado);
  servidor.on("/config", HTTP_GET, paginaConfig);
  servidor.on("/limites", HTTP_GET, salvarLimites);
  servidor.on("/padrao", HTTP_GET, restaurarPadrao);
  servidor.on("/silenciar", [] {
    if (alarme) silenciado = true;
    responder();
  });
  servidor.on("/modo", [] {
    modo = (Modo)constrain(servidor.arg("m").toInt(), 0, 2);
    memoria.putUChar("modo", modo); atualizarSaidaAgora(); responder();
  });
  servidor.on("/saida", [] {
    saidaManual = (Saida)constrain(servidor.arg("s").toInt(), 0, 3);
    memoria.putUChar("saida", saidaManual); atualizarSaidaAgora(); responder();
  });
  servidor.on("/fase", [] {
    fase = (Fase)constrain(servidor.arg("f").toInt(), 0, 1);
    if (servidor.hasArg("sem")) semanaLote = constrain(servidor.arg("sem").toInt(), 1, 6);
    memoria.putUChar("fase", fase); memoria.putUChar("semana", semanaLote);
    atualizarSaidaAgora();
    responder();
  });
  servidor.on("/hora", [] {  // exemplo: /hora?h=14&min=30
    int hh, mm;
    if (!lerNumero("h", hh) || !lerNumero("min", mm)) {
      responderErro("informe h e min com numeros");
      return;
    }
    if (hh > 23 || mm > 59) {
      responderErro("hora fora do intervalo 00:00 a 23:59");
      return;
    }
    RtcDateTime a = relogio.GetDateTime();
    uint16_t ano = a.Year();
    uint8_t mes = a.Month(), dia = a.Day(), ss = 0;
    int v;
    if (servidor.hasArg("a")) {  // data opcional: a (4 dígitos), mes, d
      String s = servidor.arg("a");
      if (s.length() != 4 || s.toInt() < 2000 || s.toInt() > 2099) {
        responderErro("ano invalido");
        return;
      }
      ano = s.toInt();
    }
    if (servidor.hasArg("mes")) {
      if (!lerNumero("mes", v) || v < 1 || v > 12) { responderErro("mes invalido"); return; }
      mes = v;
    }
    if (servidor.hasArg("d")) {
      if (!lerNumero("d", v) || v < 1 || v > 31) { responderErro("dia invalido"); return; }
      dia = v;
    }
    if (servidor.hasArg("s") && lerNumero("s", v) && v <= 59) ss = v;
    relogio.SetDateTime(RtcDateTime(ano, mes, dia, hh, mm, ss));
    responder();
  });
  servidor.onNotFound([] {
    String uri = servidor.uri();
    // Os nomes em /assets/ levam o hash do conteúdo: podem ficar em cache
    const char* cache = uri.startsWith("/assets/") ? "max-age=31536000, immutable" : "no-cache";
    if (!enviarArquivo(uri, cache)) servidor.send(404, "text/plain", "Nao encontrado");
  });
  servidor.begin();
}

// ---------- Programa principal ----------
void setup() {
  // Garante relés desligados antes de configurar os pinos como saída
  digitalWrite(PINO_RELE_QUENTE, RELE_DESLIGA);
  digitalWrite(PINO_RELE_FRIA, RELE_DESLIGA);
  digitalWrite(PINO_RELE_RESERVA, RELE_DESLIGA);
  pinMode(PINO_RELE_QUENTE, OUTPUT);
  pinMode(PINO_RELE_FRIA, OUTPUT);
  pinMode(PINO_RELE_RESERVA, OUTPUT);
  pinMode(PINO_BUZZER, OUTPUT);
  noTone(PINO_BUZZER);
  digitalWrite(PINO_BUZZER, LOW);
  pinMode(PINO_BOTAO_MODO, INPUT_PULLUP);
  pinMode(PINO_BOTAO_SEL, INPUT_PULLUP);

  Serial.begin(115200);
  Wire.begin(21, 22);

  // Procura o LCD no barramento I2C (0x20 a 0x3F) e usa o primeiro que responder
  uint8_t enderecoLcd = ENDERECO_LCD;
  bool achou = false;
  for (uint8_t a = 0x20; a <= 0x3F && !achou; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) { enderecoLcd = a; achou = true; }
  }
  if (achou) Serial.printf("LCD encontrado no endereco 0x%02X\n", enderecoLcd);
  else Serial.println("Nenhum dispositivo I2C encontrado: confira SDA (D21), SCL (D22), VCC e GND do LCD");
  lcd = new LiquidCrystal_I2C(enderecoLcd, 16, 2);
  lcd->init();
  lcd->backlight();
  escreverLinha(0, "Galinheiro TCC");
  escreverLinha(1, "Iniciando...");

  ds18b20.begin();
  ds18b20.setWaitForConversion(false);  // não trava o loop esperando a conversão
  ds18b20.requestTemperatures();
  dht.begin();
  iniciarRelogio();

  memoria.begin("galinheiro", false);
  modo        = (Modo) constrain(memoria.getUChar("modo",  AUTOMATICO), 0, 2);
  saidaManual = (Saida)constrain(memoria.getUChar("saida", NENHUMA), 0, 3);
  fase        = (Fase) constrain(memoria.getUChar("fase",  FRANGO), 0, 1);
  semanaLote  = constrain(memoria.getUChar("semana", 1), 1, 6);
  carregarMaximas();

  // Arquivos do painel. Se o LittleFS não estiver gravado, segue sem ele
  // e o endereço "/" mostra a página simples.
  arquivosOk = LittleFS.begin(false);
  if (!arquivosOk) Serial.println("LittleFS ausente: usando a pagina simples");

  WiFi.softAP(WIFI_NOME, WIFI_SENHA);  // painel em http://192.168.4.1
  configurarServidor();
  Serial.println("hora;temperatura;umidade;modo;saida");
}

void loop() {
  servidor.handleClient();
  tratarBotoes();
  tocarBuzzer();

  if (millis() - ultimaLeitura >= 2000) {
    ultimaLeitura = millis();
    RtcDateTime agora = relogio.GetDateTime();
    uint16_t minutos = minutosDoDia(agora);

    lerSensores();
    atualizarSaida(minutos);
    verificarAlarme();
    atualizarTela(agora);

    Serial.printf("%02u:%02u;%.2f;%.0f;%s;%s\n", agora.Hour(), agora.Minute(),
                  temperatura, umidade, NOME_MODO[modo], NOME_SAIDA[saidaAtual]);
  }
}
