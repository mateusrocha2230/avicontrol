// =============================================================================
// ble.h - Bluetooth Low Energy: permite que o aplicativo publicado na internet
// (instalado no celular) encontre e controle o AviControl, como os apps de
// relógios e aparelhos Bluetooth.
//
// Protocolo (serviço GATT próprio):
//   - característica REQ (write): o aplicativo escreve a requisição em quadros
//   - característica RESP (notify): o ESP32 responde em quadros
// Cada quadro: [byte flags][byte seq][dados...]   flags bit0 = último quadro
// Requisição (JSON):  {"id":1,"m":"GET","p":"/api/estado","b":{...},"t":"token"}
// Resposta: linha de cabeçalho {"id":1,"s":200,"tipo":"..."} + "\n" + corpo
// O corpo é exatamente o mesmo da API HTTP.
// =============================================================================
#pragma once

namespace ble {
void iniciar();
bool conectado();
const char* nome();   // ex.: "AviControl-1A2B"
}  // namespace ble
