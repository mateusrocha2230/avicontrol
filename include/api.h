// =============================================================================
// api.h - núcleo da API do AviControl, independente do transporte.
// A mesma API atende o Wi-Fi (HTTP) e o Bluetooth (BLE).
// =============================================================================
#pragma once

#include <Arduino.h>

#include <memory>

// Fonte de dados enviada em pedaços (evita montar respostas grandes na RAM)
class FonteEmPedacos {
 public:
  virtual ~FonteEmPedacos() {}
  // Preenche "linha"; retorna false quando esta for a última
  virtual bool proxima(String& linha) = 0;

  // Copia até "max" bytes para "buf"; retorna 0 quando acabou
  size_t preencher(uint8_t* buf, size_t max);

 private:
  String resto_;
  size_t pos_ = 0;
  bool fim_ = false;
};

// Texto já pronto entregue como fonte
class FonteTexto : public FonteEmPedacos {
 public:
  explicit FonteTexto(const String& t) : texto_(t) {}
  bool proxima(String& linha) override {
    linha = texto_;
    texto_ = String();
    return false;
  }

 private:
  String texto_;
};

struct RequisicaoApi {
  String metodo;              // "GET" ou "POST"
  String caminho;             // ex.: "/api/estado"
  String periodo;             // parâmetro ?periodo= (histórico)
  const char* corpo = nullptr;  // JSON do POST (nullptr = ausente ou grande demais)
  String token;               // sessão (cabeçalho X-Token ou campo "t" no BLE)
  const char* transporte = "wifi";  // "wifi" ou "bluetooth"
};

struct RespostaApi {
  int codigo = 200;
  String tipo = "application/json; charset=utf-8";
  String nomeArquivo;                     // se preenchido: download
  String corpo;                           // resposta curta...
  std::shared_ptr<FonteEmPedacos> fonte;  // ...ou longa, em pedaços
};

namespace api {
void iniciar();
void tratar(const RequisicaoApi& q, RespostaApi& r);
}  // namespace api
