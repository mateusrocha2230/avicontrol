// =============================================================================
// web.h - Wi-Fi (AP / AP+STA), mDNS, arquivos do aplicativo e API REST
// =============================================================================
#pragma once

#include "estado.h"

namespace web {
void iniciar(const Configuracao& c);
// Chamado pelo laço principal: reconexão do Wi-Fi da propriedade (não bloqueia)
void atualizar(uint32_t agoraMs);
int rssiSta();       // dBm, ou 0 se não conectado
}  // namespace web
