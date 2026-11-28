// =============================================================================
// web.cpp - Wi-Fi (AP / AP+STA), mDNS, arquivos do aplicativo (LittleFS) e
// adaptador HTTP da API. A lógica dos endpoints fica em api.cpp.
// =============================================================================
#include "web.h"

#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <ESPmDNS.h>
#include <LittleFS.h>
#include <WiFi.h>

#include "api.h"
#include "config.h"

namespace web {

static AsyncWebServer servidor(80);
static bool staConfigurada = false;
static uint32_t ultimaTentativaStaMs = 0;

// Junta o corpo do POST (pode chegar em pedaços). Limite de 2 KB.
static constexpr size_t MAX_CORPO = 2048;
static void coletarCorpo(AsyncWebServerRequest* r, uint8_t* dados, size_t len, size_t indice, size_t total) {
  if (total == 0 || total > MAX_CORPO) return;
  if (indice == 0) r->_tempObject = malloc(total + 1);  // liberado pela própria biblioteca
  char* buf = static_cast<char*>(r->_tempObject);
  if (buf == nullptr || indice + len > total) return;
  memcpy(buf + indice, dados, len);
  if (indice + len == total) buf[total] = 0;
}

// Converte a requisição HTTP para a API comum e devolve a resposta
static void tratarApi(AsyncWebServerRequest* r) {
  RequisicaoApi q;
  q.metodo = (r->method() == HTTP_POST) ? "POST" : ((r->method() == HTTP_GET) ? "GET" : "OUTRO");
  q.caminho = r->url();
  if (r->hasParam("periodo")) q.periodo = r->getParam("periodo")->value();
  q.corpo = static_cast<const char*>(r->_tempObject);
  const AsyncWebHeader* h = r->getHeader("X-Token");
  if (h != nullptr) q.token = h->value();
  q.transporte = "wifi";

  RespostaApi resp;
  api::tratar(q, resp);

  AsyncWebServerResponse* out;
  if (resp.fonte) {
    auto fonte = resp.fonte;
    out = r->beginChunkedResponse(resp.tipo.c_str(), [fonte](uint8_t* buf, size_t max, size_t) -> size_t {
      return fonte->preencher(buf, max);
    });
    out->setCode(resp.codigo);
  } else {
    out = r->beginResponse(resp.codigo, resp.tipo.c_str(), resp.corpo);
  }
  out->addHeader("Cache-Control", "no-store");
  if (resp.nomeArquivo.length()) {
    out->addHeader("Content-Disposition", "attachment; filename=\"" + resp.nomeArquivo + "\"");
  }
  r->send(out);
}

// Página exibida se o LittleFS ainda não foi gravado
static const char PAGINA_SEM_FS[] PROGMEM =
    "<!doctype html><html lang=\"pt-BR\"><head><meta charset=\"utf-8\">"
    "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\"><title>AviControl</title></head>"
    "<body style=\"font-family:sans-serif;padding:16px;font-size:18px\"><h1>AviControl</h1>"
    "<p>O controlador está funcionando, mas os arquivos do aplicativo não foram gravados.</p>"
    "<p>Grave a pasta <b>data/</b> no LittleFS: <code>pio run -t uploadfs</code>.</p>"
    "<p>Enquanto isso, a API responde em <a href=\"/api/estado\">/api/estado</a>.</p></body></html>";

void iniciar(const Configuracao& c) {
  // --- Wi-Fi ---
  WiFi.persistent(false);  // não grava credenciais na flash do Wi-Fi
  staConfigurada = c.staSsid[0] != 0;
  WiFi.mode(staConfigurada ? WIFI_AP_STA : WIFI_AP);
  WiFi.softAPConfig(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1), IPAddress(255, 255, 255, 0));
  WiFi.softAP(WIFI_AP_SSID, c.apSenha);
  if (staConfigurada) {
    WiFi.setAutoReconnect(false);  // reconexão controlada em atualizar()
    WiFi.begin(c.staSsid, c.staSenha[0] != 0 ? c.staSenha : nullptr);
    ultimaTentativaStaMs = millis();
  }
  if (MDNS.begin(MDNS_NOME)) MDNS.addService("http", "tcp", 80);

  // --- API: todos os caminhos /api/... ---
  servidor.on("/api", HTTP_GET | HTTP_POST, tratarApi, nullptr, coletarCorpo);

  // --- Aplicativo (arquivos do LittleFS) ---
  servidor.serveStatic("/", LittleFS, "/").setDefaultFile("index.html").setCacheControl("no-cache");

  servidor.onNotFound([](AsyncWebServerRequest* r) {
    if (r->url().startsWith("/api/")) {
      r->send(404, "application/json; charset=utf-8", "{\"ok\":false,\"erro\":\"Endpoint não encontrado.\"}");
    } else if (!LittleFS.exists("/index.html")) {
      r->send(200, "text/html; charset=utf-8", PAGINA_SEM_FS);
    } else {
      r->redirect("/");
    }
  });
  servidor.begin();
}

void atualizar(uint32_t agoraMs) {
  if (!staConfigurada) return;
  if (WiFi.status() == WL_CONNECTED) return;
  // Tenta reconectar a cada 60 s (tentativas seguidas atrapalham o ponto de acesso)
  if (agoraMs - ultimaTentativaStaMs < 60000UL) return;
  ultimaTentativaStaMs = agoraMs;
  WiFi.reconnect();
}

int rssiSta() { return WiFi.status() == WL_CONNECTED ? WiFi.RSSI() : 0; }

}  // namespace web
