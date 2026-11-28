// =============================================================================
// ble.cpp - servidor BLE (NimBLE) que dá acesso à mesma API do Wi-Fi.
//
// As requisições são montadas no callback do BLE e processadas numa tarefa
// própria, para nunca travar o laço de controle nem a pilha Bluetooth.
// =============================================================================
#include "ble.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <NimBLEDevice.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

#include <string>

#include "api.h"

namespace ble {

// UUIDs próprios do AviControl (os mesmos usados no aplicativo)
static const char* UUID_SERVICO = "7a1c0001-3b2e-4c8f-9d10-5a7e6c0a1b01";
static const char* UUID_REQ = "7a1c0002-3b2e-4c8f-9d10-5a7e6c0a1b01";
static const char* UUID_RESP = "7a1c0003-3b2e-4c8f-9d10-5a7e6c0a1b01";

static constexpr size_t MAX_REQUISICAO = 2048;
static constexpr uint32_t PAUSA_QUADRO_MS = 15;  // folga para a pilha BLE

static NimBLECharacteristic* chResp = nullptr;
static volatile bool ligado = false;
static volatile uint16_t mtu = 23;
static char nomeDispositivo[24] = "AviControl";
static QueueHandle_t fila = nullptr;

// Montagem da requisição (só acessada pela tarefa do NimBLE)
static std::string montando;
static uint8_t seqEsperado = 0;

class CallbacksServidor : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer* s, ble_gap_conn_desc* desc) override {
    ligado = true;
    mtu = s->getPeerMTU(desc->conn_handle);
    montando.clear();
    seqEsperado = 0;
  }
  void onDisconnect(NimBLEServer*) override {
    ligado = false;
    mtu = 23;
    montando.clear();
    NimBLEDevice::startAdvertising();  // volta a aparecer para o aplicativo
  }
  void onMTUChange(uint16_t m, ble_gap_conn_desc*) override { mtu = m; }
};

class CallbacksRequisicao : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic* c) override {
    NimBLEAttValue v = c->getValue();
    const size_t n = v.length();
    if (n < 2) return;
    const uint8_t* d = v.data();
    const uint8_t flags = d[0];
    const uint8_t seq = d[1];
    if (seq == 0) {
      montando.clear();  // primeiro quadro de uma nova requisição
    } else if (seq != seqEsperado) {
      montando.clear();  // quadro perdido: descarta (o aplicativo repete)
      seqEsperado = 0;
      return;
    }
    seqEsperado = (uint8_t)(seq + 1);
    if (montando.size() + (n - 2) > MAX_REQUISICAO) {
      montando.clear();
      seqEsperado = 0;
      return;
    }
    montando.append(reinterpret_cast<const char*>(d + 2), n - 2);
    if (flags & 0x01) {
      std::string* pronta = new std::string(montando);
      montando.clear();
      seqEsperado = 0;
      if (xQueueSend(fila, &pronta, 0) != pdTRUE) delete pronta;  // fila cheia: descarta
    }
  }
};

// Cabeçalho + corpo da API, enviados como uma única sequência de quadros
class FonteEnvelope : public FonteEmPedacos {
 public:
  FonteEnvelope(const String& cabecalho, std::shared_ptr<FonteEmPedacos> corpo)
      : cabecalho_(cabecalho), corpo_(corpo) {}
  bool proxima(String& linha) override {
    if (!cabecalhoEnviado_) {
      cabecalhoEnviado_ = true;
      linha = cabecalho_;
      return true;
    }
    return corpo_->proxima(linha);
  }

 private:
  String cabecalho_;
  std::shared_ptr<FonteEmPedacos> corpo_;
  bool cabecalhoEnviado_ = false;
};

static void enviar(FonteEmPedacos& fonte) {
  uint8_t buf[512];
  uint8_t seq = 0;
  bool fim = false;
  while (!fim && ligado) {
    size_t carga = (mtu > 8) ? (size_t)mtu - 3 - 2 : 18;  // 3 do ATT + 2 do nosso cabeçalho
    if (carga > sizeof(buf) - 2) carga = sizeof(buf) - 2;
    const size_t n = fonte.preencher(buf + 2, carga);
    fim = n < carga;
    buf[0] = fim ? 0x01 : 0x00;
    buf[1] = seq++;
    chResp->setValue(buf, n + 2);
    chResp->notify();
    vTaskDelay(pdMS_TO_TICKS(PAUSA_QUADRO_MS));
  }
}

static void processar(const std::string& texto) {
  JsonDocument d;
  int id = 0;
  RespostaApi resp;
  String corpo;
  if (deserializeJson(d, texto.c_str()) || !d.is<JsonObject>()) {
    resp.codigo = 400;
    resp.corpo = "{\"ok\":false,\"erro\":\"Requisição Bluetooth inválida.\"}";
  } else {
    id = d["id"] | 0;
    RequisicaoApi q;
    q.metodo = d["m"] | "GET";
    String caminho = d["p"] | "";
    const int interrogacao = caminho.indexOf('?');
    if (interrogacao >= 0) {
      const String consulta = caminho.substring(interrogacao + 1);
      caminho = caminho.substring(0, interrogacao);
      const int pos = consulta.indexOf("periodo=");
      if (pos >= 0) {
        int fimValor = consulta.indexOf('&', pos);
        if (fimValor < 0) fimValor = consulta.length();
        q.periodo = consulta.substring(pos + 8, fimValor);
      }
    }
    q.caminho = caminho;
    if (!d["b"].isNull()) serializeJson(d["b"], corpo);
    q.corpo = corpo.length() ? corpo.c_str() : nullptr;
    q.token = d["t"] | "";
    q.transporte = "bluetooth";
    api::tratar(q, resp);
  }
  String cab = "{\"id\":" + String(id) + ",\"s\":" + String(resp.codigo) + ",\"tipo\":\"" + resp.tipo + "\"}\n";
  std::shared_ptr<FonteEmPedacos> corpoFonte = resp.fonte ? resp.fonte : std::make_shared<FonteTexto>(resp.corpo);
  FonteEnvelope envelope(cab, corpoFonte);
  enviar(envelope);
}

static void tarefa(void*) {
  for (;;) {
    std::string* req = nullptr;
    if (xQueueReceive(fila, &req, portMAX_DELAY) == pdTRUE && req != nullptr) {
      if (ligado) processar(*req);
      delete req;
    }
  }
}

void iniciar() {
  const uint64_t mac = ESP.getEfuseMac();
  snprintf(nomeDispositivo, sizeof(nomeDispositivo), "AviControl-%02X%02X", (unsigned)((mac >> 32) & 0xFF),
           (unsigned)((mac >> 40) & 0xFF));
  fila = xQueueCreate(4, sizeof(std::string*));

  NimBLEDevice::init(nomeDispositivo);
  NimBLEDevice::setMTU(517);
  NimBLEDevice::setPower(ESP_PWR_LVL_P9);

  NimBLEServer* servidor = NimBLEDevice::createServer();
  servidor->setCallbacks(new CallbacksServidor());
  NimBLEService* servico = servidor->createService(UUID_SERVICO);
  NimBLECharacteristic* chReq = servico->createCharacteristic(UUID_REQ, NIMBLE_PROPERTY::WRITE);
  chReq->setCallbacks(new CallbacksRequisicao());
  chResp = servico->createCharacteristic(UUID_RESP, NIMBLE_PROPERTY::NOTIFY);
  servico->start();

  NimBLEAdvertising* anuncio = NimBLEDevice::getAdvertising();
  anuncio->addServiceUUID(UUID_SERVICO);
  anuncio->setScanResponse(true);  // nome do dispositivo vai na resposta de varredura
  anuncio->start();

  xTaskCreatePinnedToCore(tarefa, "ble_api", 8192, nullptr, 1, nullptr, 0);
}

bool conectado() { return ligado; }
const char* nome() { return nomeDispositivo; }

}  // namespace ble
