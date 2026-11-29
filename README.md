# AviControl

Controlador de iluminação e temperatura para galinheiro, feito como protótipo de TCC em Eletrotécnica.

O ESP32 controla dois circuitos de lâmpadas de 12 V (halógenas "QUENTE" e LEDs "FRIA") pela hora e pela temperatura, mede temperatura e umidade e emite alarmes.

O **aplicativo** pode ser usado de dois jeitos (é o mesmo código, na pasta `data/`):

- **Publicado na internet e instalado no celular** (como os apps de relógios e aparelhos Bluetooth): abre mesmo sem o equipamento, tem modo demonstração, e é por ele que você **procura e conecta** o AviControl, via **Bluetooth**.
- **Servido pelo próprio ESP32** em `http://192.168.4.1`, pelo Wi-Fi do equipamento, sem internet.

> **Regra principal:** quem decide é sempre o ESP32. O aplicativo só lê dados e envia ajustes. Se o Wi-Fi ou o celular caírem, o controle continua funcionando.

---

## Sumário

1. [Lista de materiais](#1-lista-de-materiais)
2. [Ligações (pino por pino)](#2-ligações-pino-por-pino)
3. [Estrutura do projeto](#3-estrutura-do-projeto)
4. [Como gravar (PlatformIO e Arduino IDE)](#4-como-gravar)
5. [Primeiro acesso ao aplicativo](#5-primeiro-acesso-ao-aplicativo)
   - [5.1 Publicar e instalar o aplicativo (Bluetooth)](#51-publicar-e-instalar-o-aplicativo-bluetooth)
6. [Funcionamento do controle](#6-funcionamento-do-controle)
7. [Telas do aplicativo](#7-telas-do-aplicativo)
8. [API REST](#8-api-rest)
9. [Display, serial e botões](#9-display-serial-e-botões)
10. [Testes unitários](#10-testes-unitários)
11. [Roteiro de testes de bancada](#11-roteiro-de-testes-de-bancada)
12. [Decisões de projeto](#12-decisões-de-projeto)

---

## 1. Lista de materiais

| Qtd | Item | Observação |
|---|---|---|
| 1 | ESP32 DevKit V1, 30 pinos (ESP-WROOM-32) | alimentado em 5 V pelo VIN |
| 1 | Conversor buck LM2596 | 12 V → 5 V (ESP32, relés, buzzer) |
| 1 | Fonte 12 V | dimensionada para as lâmpadas (2×20 W + 2×LED, com folga) |
| 1 | Sensor DS18B20 à prova d'água | sensor principal de temperatura |
| 1 | Sensor DHT22 (AM2302) | umidade e reserva de temperatura |
| 1 | Display OLED 0,96" SSD1306 128×64 I2C | endereço 0x3C |
| 1 | RTC DS3231 com bateria CR2032 | mantém a hora sem energia |
| 1 | Módulo relé de 4 canais 5 V com optoacoplador | IN1, IN2, IN3 em uso |
| 2 | Lâmpadas halógenas G4 12 V 20 W | circuito QUENTE |
| 2 | Lâmpadas LED G4 12 V 6500 K | circuito FRIA |
| 2 | Botões táteis | MODO e SELEÇÃO |
| 1 | Buzzer ativo 5 V | alarme |
| 1 | Transistor BC547 + resistor de 1 kΩ na base | acionamento do buzzer |
| 1 | Resistor de 4,7 kΩ | pull-up do DS18B20 |
| 1 | Resistor de 10 kΩ | pull-up do DHT22 |
| — | Bornes, fios, caixa, fusível no 12 V | |

## 2. Ligações (pino por pino)

| ESP32 | Ligado a | Observação |
|---|---|---|
| VIN | saída 5 V do LM2596 | alimentação |
| GND | GND comum (LM2596, sensores, relés, buzzer) | |
| 3V3 | VCC do DS18B20, DHT22, OLED e DS3231 | |
| **GPIO4** | DATA do DS18B20 | resistor de **4,7 kΩ** entre DATA e 3,3 V |
| **GPIO27** | DATA do DHT22 | resistor de **10 kΩ** entre DATA e 3,3 V |
| **GPIO21** | SDA do OLED e do DS3231 | barramento I2C |
| **GPIO22** | SCL do OLED e do DS3231 | barramento I2C |
| **GPIO26** | IN1 do módulo de relés | circuito **QUENTE** (halógenas) |
| **GPIO25** | IN2 do módulo de relés | circuito **FRIA** (LEDs) |
| **GPIO33** | IN3 do módulo de relés | **reserva** (futuro ventilador) |
| **GPIO32** | botão **MODO** → GND | `INPUT_PULLUP` interno |
| **GPIO14** | botão **SELEÇÃO** → GND | `INPUT_PULLUP` interno |
| **GPIO13** | base do BC547 (via 1 kΩ) | buzzer ativo 5 V entre +5 V e coletor; emissor no GND |

Carga dos relés: o +12 V passa pelo **COM** e sai pelo contato **NA** (normalmente aberto) para cada circuito de lâmpadas. Se o comando falhar ou o ESP32 desligar, o relé desenergiza e as lâmpadas **apagam**.

Nível de acionamento dos relés: muitos módulos com optoacoplador acionam em nível **BAIXO**. Isso é ajustado em `include/config.h`:

```cpp
constexpr uint8_t RELE_ATIVO_EM = LOW;   // troque para HIGH se o seu módulo acionar em nível alto
```

## 3. Estrutura do projeto

```
AviControl/
├─ platformio.ini            ambientes esp32dev, esp32dev_simulacao e native
├─ include/
│  ├─ config.h               pinos, constantes, MODO_SIMULACAO, RELE_ATIVO_EM
│  ├─ controle.h             lógica de decisão PURA (sem hardware)
│  ├─ estado.h               configuração, estado e área compartilhada com a web
│  ├─ api.h                  API comum a Wi-Fi e Bluetooth
│  ├─ ble.h  web.h           transportes: Bluetooth (BLE) e Wi-Fi (HTTP)
│  ├─ sensores.h  relogio.h  saidas.h  alarme.h  display.h
│  ├─ armazenamento.h  historico.h  botoes.h
├─ src/
│  ├─ main.cpp               setup() e laço não bloqueante
│  ├─ controle.cpp           lógica pura (também compilada no computador)
│  └─ (um .cpp por módulo)
├─ data/                     aplicativo (vai para o LittleFS E pode ser publicado)
│  ├─ index.html  app.css  app.js
│  ├─ manifest.webmanifest  sw.js       instalação no celular e uso offline
│  └─ icone.svg  icone-192.png  icone-512.png
├─ .github/workflows/publicar-app.yml   publica data/ no GitHub Pages
└─ test/test_controle/       testes unitários nativos (Unity)
```

| Módulo | Responsabilidade |
|---|---|
| `config` | pinos e constantes de hardware |
| `controle` | faixas por semana, horários (com meia-noite), transição, regra 24 h com histerese, escolha do sensor, média móvel, alarme, proteção dos relés, validação. **Sem Arduino.** |
| `sensores` | DS18B20 (não bloqueante) e DHT22, ou simulação |
| `relogio` | DS3231 + relógio de software entre as leituras |
| `saidas` | relés (proteção de 30 s, contadores) e buzzer |
| `alarme` | estado do alarme, bipe, lista de eventos |
| `display` | OLED com o layout do TCC |
| `armazenamento` | Preferences (configuração e contadores com CRC) |
| `historico` | buffer circular de 8 dias na RAM + LittleFS, gravado em blocos |
| `api` | todos os endpoints (estado, controle, configuração, histórico...), sem depender do transporte |
| `web` | Wi-Fi AP/AP+STA, mDNS, arquivos do aplicativo e adaptador HTTP da API |
| `ble` | servidor Bluetooth (NimBLE) que dá acesso à mesma API |

## 4. Como gravar

São duas gravações: o **firmware** e o **sistema de arquivos LittleFS** (pasta `data/`, com o aplicativo).

### 4.1 PlatformIO (recomendado)

1. Instale o VS Code e a extensão **PlatformIO IDE**.
2. Abra a pasta `AviControl`.
3. Conecte o ESP32 pelo USB.
4. No terminal do PlatformIO:

```bash
pio run -e esp32dev -t upload        # grava o firmware
pio run -e esp32dev -t uploadfs      # grava o aplicativo (pasta data/) no LittleFS
pio device monitor                   # abre a serial em 115200
```

Para testar **sem sensores**, use o ambiente de simulação:

```bash
pio run -e esp32dev_simulacao -t upload
pio run -e esp32dev_simulacao -t uploadfs
```

> Se a gravação não começar, segure o botão **BOOT** da placa quando aparecer `Connecting...`.

> O projeto usa a partição **`huge_app.csv`** (3 MB de programa, ~896 KB de LittleFS, sem OTA), porque Wi-Fi + Bluetooth passam de 1,2 MB. Ao trocar de partição, grave o firmware **e** o LittleFS de novo.

> **Atenção:** `uploadfs` regrava a partição inteira do LittleFS, então **apaga o histórico e a lista de alarmes**. A configuração (Preferences) e os contadores dos relés **não** são apagados. Regrave o LittleFS só quando o aplicativo mudar.

### 4.2 Arduino IDE (2.x)

1. Em *Preferências → URLs adicionais*, adicione o pacote do ESP32 da Espressif e instale **esp32 by Espressif Systems** (versão 2.0.x) no Gerenciador de Placas.
2. Placa: **ESP32 Dev Module**. Esquema de partição: **Huge APP (3MB No OTA/1MB SPIFFS)** (Wi-Fi + Bluetooth não cabem na partição padrão; o LittleFS usa a área "SPIFFS").
3. Instale as bibliotecas (Gerenciador de Bibliotecas): *OneWire*, *DallasTemperature*, *DHT sensor library* (Adafruit), *Adafruit Unified Sensor*, *RTClib*, *Adafruit SSD1306*, *Adafruit GFX Library*, *ArduinoJson* (7.x), *ESP Async WebServer* e *Async TCP* (ambas do autor **ESP32Async**) e *NimBLE-Arduino* (versão **1.4.x**, autor h2zero).
4. Crie uma pasta chamada `AviControl` com um arquivo `AviControl.ino` vazio e copie para dentro dela **todos** os arquivos de `src/` e `include/` (todos na mesma pasta). Abra o `.ino` e grave.
5. Para o aplicativo: instale o plugin **arduino-littlefs-upload** (arquivo `.vsix` na pasta `plugins` da Arduino IDE 2), coloque a pasta `data/` dentro da pasta do sketch e use *Ctrl+Shift+P → Upload LittleFS to Pico/ESP8266/ESP32*.
6. Para o modo simulação na Arduino IDE, mude `#define MODO_SIMULACAO 0` para `1` em `config.h`.

## 5. Primeiro acesso ao aplicativo

1. Ligue o equipamento. O OLED mostra "AviControl" e depois a tela de operação.
2. No celular, conecte-se ao Wi-Fi **`Galinheiro-TCC`**, senha **`galinha123`**.
   - Se o celular avisar que a rede "não tem internet", escolha **manter a conexão**.
3. Abra o navegador em **http://192.168.4.1**.
4. A tela **Monitor** abre sem senha. Para controlar ou configurar, o aplicativo pede a senha do aplicativo: **`avicontrol`**.
5. Primeiros ajustes, em **Config.**:
   - **Acertar pela hora do celular** (se o RTC for novo ou estiver sem bateria);
   - fase do lote e **data de alojamento**;
   - **troque as duas senhas** (aplicativo e Wi-Fi). A senha do Wi-Fi vale depois de reiniciar.
6. Opcional: informe a rede Wi-Fi da propriedade. Depois de reiniciar, o equipamento também fica acessível nessa rede, em **http://avicontrol.local** (ou pelo IP mostrado na tela Sistema). O ponto de acesso `Galinheiro-TCC` continua ativo.

> O aplicativo é todo servido pelo ESP32 (HTML, CSS e JavaScript puros, sem CDN). Funciona sem internet.

### 5.1 Publicar e instalar o aplicativo (Bluetooth)

Assim o AviControl funciona como os apps de relógios e aparelhos Bluetooth: você instala o aplicativo, ele abre **sem o equipamento** (com modo demonstração) e é **por ele** que você procura e conecta o controlador.

**Por que Bluetooth?** Um site publicado usa HTTPS, e o navegador **bloqueia** que uma página HTTPS converse com `http://192.168.4.1` (conteúdo misto). O Bluetooth (API Web Bluetooth) é o caminho que os navegadores permitem. Pelo Bluetooth passa **exatamente a mesma API** do Wi-Fi: todas as telas funcionam igual.

#### Publicar (escolha uma opção; ambas são gratuitas e com HTTPS)

**Opção A: Netlify Drop (mais rápida, sem programação)**
1. Acesse **app.netlify.com/drop** e crie uma conta.
2. Arraste a **pasta `data/`** inteira para a página.
3. Pronto: você recebe um endereço `https://...netlify.app`. Para atualizar, arraste a pasta de novo.

**Opção B: GitHub Pages (automático a cada mudança)**
1. Crie um repositório no GitHub e envie o projeto (branch `main`).
2. No repositório: **Settings → Pages → Source: GitHub Actions**.
3. O fluxo `.github/workflows/publicar-app.yml` publica a pasta `data/` sozinho a cada `push` que mexer em `data/`. O endereço fica `https://SEU-USUARIO.github.io/NOME-DO-REPOSITORIO/`.

> Ao publicar uma nova versão do aplicativo, troque `VERSAO` no início de `data/sw.js` (ex.: `avicontrol-v3`) para os celulares baixarem a versão nova.

#### Instalar no celular
1. Abra o endereço publicado no **Chrome (Android)**.
2. Toque em **"Instalar o aplicativo no celular"** na tela inicial do app (ou menu ⋮ → **Instalar app**). O ícone do AviControl aparece junto com os outros apps.
3. Depois da primeira abertura, o aplicativo abre **mesmo sem internet**.

#### Conectar ao equipamento
1. Ligue o Bluetooth do celular e fique perto do equipamento (até ~10 m).
2. Na tela **Conectar**, toque em **"Procurar equipamento (Bluetooth)"**.
3. Escolha **`AviControl-XXXX`** na lista (XXXX vem do endereço da placa e aparece também na tela Sistema).
4. Pronto: as telas funcionam como pelo Wi-Fi. Se a conexão cair, o aplicativo tenta reconectar sozinho.

Outras opções da tela Conectar:
- **Abrir pelo Wi-Fi do equipamento**: abre `http://192.168.4.1` (conecte-se antes à rede `Galinheiro-TCC`).
- **Ver demonstração**: interface completa com um equipamento simulado dentro do app (senha `avicontrol`). Serve para apresentar o projeto e treinar o uso.

#### Compatibilidade

| Celular / navegador | Bluetooth pelo app |
|---|---|
| Android + Chrome (ou Edge, Samsung Internet) | ✅ |
| Computador Windows/Mac/Linux + Chrome ou Edge | ✅ |
| iPhone + Safari | ❌ (a Apple não libera Web Bluetooth). Use o navegador gratuito **Bluefy** ou o modo Wi-Fi |
| Firefox | ❌ (use o modo Wi-Fi) |

## 6. Funcionamento do controle

Ciclo não bloqueante: a cada **2 s** o ESP32 lê os sensores, decide a saída, atualiza o alarme, o display, a serial e o estado do aplicativo. Botões, comandos do aplicativo, relés e buzzer são tratados continuamente.

### 6.1 Modos

| Modo | Comportamento |
|---|---|
| **AUTOMÁTICO** | regra de horário + temperatura (abaixo) |
| **MANUAL** | saída escolhida: DESLIGADA, QUENTE, FRIA ou QUENTE+FRIA |
| **MONITORAMENTO** | as duas lâmpadas apagadas; só mede, exibe e alerta |

### 6.2 Faixas de temperatura

| Fase | Faixa (°C) |
|---|---|
| Frango, semana 1 | 32–35 |
| Frango, semana 2 | 29–32 |
| Frango, semana 3 | 26–29 |
| Frango, semana 4 | 23–26 |
| Frango, semana 5 | 20–23 |
| Frango, semana 6 | 19–21 |
| Pintinhas de postura (fase de cria), semanas 1 a 6 | mesmas faixas semanais do frango (32–35 → 19–21) |
| Poedeira em produção | definida pelo usuário (padrão 20–28) |

A semana avança sozinha a partir da **data de alojamento** (dia 0 a 6 = semana 1, e assim por diante; após a semana 6, fica na 6). A semana também pode ser **fixada** na configuração.

**Pintinhas de postura (fase de cria):** futuras poedeiras da 1ª à 6ª semana de vida. Usam a curva semanal de aquecimento da Tabela 1 e um **programa de luz próprio**, com menos horas de luz que o frango (excesso de luz nessa fase adianta a maturidade das aves). Depois da 6ª semana, mude o tipo de criação no app (a faixa fica parada na semana 6).

### 6.3 Programa de luz (editável)

| Fase | Liga | Desliga |
|---|---|---|
| Frango, semana 1 | 00:30 | 23:30 |
| Frango, semanas 2–6 | 04:00 | 22:00 |
| Pintinhas de postura (cria), semana 1 | 01:00 | 23:00 |
| Pintinhas de postura (cria), semanas 2–6 | 05:00 | 19:00 |
| Poedeira | 04:00 | 20:00 |

> Os horários da fase de cria são uma **sugestão inicial**. Confira com o manual da linhagem das aves e ajuste no app.

- **Transição:** nos primeiros e nos últimos 30 min do período (editável), a saída de horário é **QUENTE**; no restante, **FRIA**.
- Os intervalos podem passar da meia-noite (ex.: liga 18:00, desliga 06:00).

### 6.4 Regra "luz 24 h pela temperatura" (ligada por padrão)

Com histerese **H** (padrão 2 °C):

| Situação | Estado | Saída |
|---|---|---|
| leitura < limite baixo | AQUECENDO | QUENTE |
| leitura > limite alto | ESFRIANDO | FRIA |
| AQUECENDO e leitura ≥ min(alto, baixo + H) | volta a NORMAL | |
| ESFRIANDO e leitura ≤ max(baixo, alto − H) | volta a NORMAL | |
| NORMAL, dentro do horário | NORMAL | saída de horário |
| NORMAL, fora do horário | NORMAL | QUENTE (a luz nunca apaga) |
| sem leitura válida | — | saída de horário; fora do horário, QUENTE; alarme de SENSOR |

Com a regra **desligada**, vale só o programa de luz, com período escuro.

### 6.5 Sensores

- DS18B20 é o principal. Se falhar (desconectado ou −127 °C), usa a temperatura do DHT22 e marca **sensor reserva**. Se os dois falharem, a temperatura fica inválida.
- Leituras fora de −20 a 80 °C são descartadas. Média móvel de 5 leituras (10 s); o filtro recomeça quando o sensor em uso muda.

### 6.6 Alarme

- Ativo quando a temperatura está **fora da faixa** ou **inválida**.
- Buzzer: bipe de 200 ms a cada 2 s.
- O botão **SELEÇÃO** ou o aplicativo **silenciam** o som; o aviso visual continua.
- **Rearma sozinho** quando a temperatura volta à faixa.

### 6.7 Proteção dos relés

Cada relé só pode trocar de estado **30 s** depois da troca anterior. A primeira troca após ligar é imediata. Enquanto uma troca espera, o aplicativo mostra "aguardando proteção do relé".

### 6.8 Persistência

Gravado em Preferences (NVS), com verificação de integridade (CRC): modo, saída manual, fase, data de alojamento, semana fixa, horários, transição, regra 24 h, histerese, limites da poedeira, potências das lâmpadas, senhas e Wi-Fi. Depois de uma queda de energia, o equipamento volta exatamente como estava, com a hora do RTC.

Contadores de acionamentos e tempo ligado dos relés são gravados a cada 10 min.

### 6.9 Histórico

- Um registro a cada 5 min (temperatura, umidade, saída, modo, alarme, sensor reserva, relé reserva), alinhado ao relógio.
- Buffer circular de **2304 registros (8 dias)** no arquivo `/historico.bin` do LittleFS, com 8 bytes por registro.
- Para poupar a flash, a gravação é feita em **blocos de 6 registros (30 min)**. Em uma queda de energia, perdem-se no máximo os últimos 30 min de histórico; o controle não é afetado.
- Eventos de alarme (até 50) em `/alarmes.bin`, gravados no máximo 1 vez por minuto.

## 7. Telas do aplicativo

A interface usa **linguagem do dia a dia**, para qualquer pessoa entender. O que é técnico continua disponível, dentro de seções **"Mais detalhes"** / **"Informações técnicas"** que abrem com um toque.

| Tela | Conteúdo |
|---|---|
| **Início** (Monitor) | cartão grande com a situação em uma frase: **✅ Tudo certo**, **🥶 Temperatura BAIXA DEMAIS**, **🥵 Temperatura ALTA DEMAIS** ou **⚠️ Problema no sensor**, com o valor e o limite ideal; temperatura grande com **régua de cores** (frio / ideal / quente); umidade; luz acesa; frase explicando **o que o aparelho está fazendo** (ex.: "Está frio. A luz quente está acesa para aquecer até 28,0 °C."). Em *Mais detalhes*: modo, criação/semana, horário das luzes, regra 24 h, aviso, sensor em uso, tomada extra, hora do aparelho, hora da atualização e o motivo técnico |
| **Luzes** (Controle) | como o aparelho deve funcionar (**Automático**, **Manual**, **Só observar**), escolher as luzes no manual (Apagadas, Quente, Fria, As duas), **parar o som do alarme**, **Apagar todas as luzes** (vai para "Só observar" e desliga a tomada extra) e tomada extra/relé reserva (com confirmação) |
| **Ajustes** (Configuração) | tipo de criação, dia em que os pintinhos chegaram ou semana escolhida à mão, temperatura ideal da poedeira, horário de acender/apagar, minutos de luz quente, luz o dia todo pela temperatura (regra 24 h), folga de temperatura (histerese), potência das lâmpadas, **usar a hora do celular**; senhas e Wi-Fi em *avançado* |
| **Histórico** | gráfico em `<canvas>` (último dia ou última semana) de temperatura e umidade, faixas de luz quente, luz fria e alarme, tempo de luz acesa e gasto de energia (kWh), **avisos que aconteceram** (🥶 baixa demais, 🥵 alta demais, ⚠️ sensor; início, fim, duração) e **Baixar planilha (CSV)** |
| **Aparelho** (Sistema) | resumo com ✓/✗: tempo funcionando, sonda, sensor de umidade, se os sensores concordam (diferença > 2 °C), relógio; conexão deste celular. Em *Informações técnicas*: versão, motivo do último reinício, memória, armazenamento, acionamentos e horas de cada relé, rede, RSSI, Bluetooth. Botão **Reiniciar** |

O estado é atualizado a cada **3 s** (polling). Uma faixa no topo de qualquer tela mostra o alarme ativo e **diz se a temperatura está baixa ou alta demais** (azul para frio, vermelha para calor), com o botão **Parar o som**; uma faixa cinza avisa quando o aparelho não responde.

## 8. API REST

Todas as respostas são JSON (UTF-8). Endpoints de **leitura** são livres. Endpoints de **escrita** exigem o cabeçalho `X-Token`, obtido em `/api/login`. Em caso de erro, a resposta traz `{"ok": false, "erro": "mensagem"}` e um código HTTP: 400 (valor inválido), 401 (sem login), 403 (senha errada), 429 (muitas tentativas), 503 (controlador ocupado; tente de novo).

As datas/horas numéricas (`epoch`, `inicio`, `fim`, pontos do histórico) estão em **"epoch local"**: segundos desde 01/01/1970 na **hora local** do equipamento, sem fuso.

### `POST /api/login`
Corpo: `{"senha": "avicontrol"}` → `{"ok": true, "token": "32 caracteres hex"}`.
O token vale 12 h sem uso; até 4 sessões. Após 5 senhas erradas, bloqueia por 1 min.

### `POST /api/logout`
Cabeçalho `X-Token`. Encerra a sessão.

### `GET /api/estado`
```json
{
  "versao": "1.0.0", "simulacao": false,
  "horaValida": true, "epoch": 1795788600, "hora": "07:50:00", "data": "28/11/2026",
  "temperatura": 26.7, "fonte": "DS18B20", "sensorReserva": false, "umidade": 65,
  "faixa": {"min": 26.0, "max": 29.0}, "situacao": "dentro",
  "modo": "AUTOMATICO", "saida": "FRIA", "saidaDesejada": "FRIA", "saidaManual": "DESLIGADA",
  "motivo": "programa de luz: dentro do horário", "motivoCodigo": "HORARIO", "alvo": null,
  "aguardandoRele": false, "estadoTermico": "NORMAL",
  "fase": "FRANGO", "semana": 3, "semanaFixa": 0, "luz24h": true,
  "horario": {"liga": "04:00", "desliga": "22:00"},
  "alarme": {"ativo": false, "tipo": "NENHUM", "detalhe": "NENHUM", "silenciado": false},
  "reserva": false, "reservaDesejada": false, "uptime": 3600
}
```
`temperatura` e `umidade` são `null` sem leitura válida. `situacao`: `abaixo`, `dentro`, `acima` ou `sem leitura`. `saida` é o estado real dos relés; `saidaDesejada` pode diferir durante a proteção de 30 s. `alarme.tipo`: `NENHUM`, `TEMPERATURA` ou `SENSOR`; `detalhe`: `TEMP_BAIXA`, `TEMP_ALTA`, `SENSOR`. `motivoCodigo` (`MANUAL`, `MONITORAMENTO`, `HORARIO_TRANSICAO`, `HORARIO`, `ESCURO`, `FORA_HORARIO_24H`, `AQUECENDO`, `ESFRIANDO`, `SEM_SENSOR`, `SEM_HORA`) e `alvo` (°C, em AQUECENDO/ESFRIANDO) servem para o aplicativo montar a frase em linguagem simples; `aguardandoRele` indica troca esperando a proteção de 30 s.

### `POST /api/controle` *(login)*
Todos os campos são opcionais; envie só o que quer mudar.
```json
{"modo": "MANUAL", "saida": "QUENTE+FRIA", "silenciar": true, "reserva": false, "apagarTudo": true}
```
- `modo`: `AUTOMATICO`, `MANUAL`, `MONITORAMENTO`
- `saida` (saída manual): `DESLIGADA`, `QUENTE`, `FRIA`, `QUENTE+FRIA`
- `silenciar`: `true` silencia o som do alarme atual
- `reserva`: liga/desliga o relé IN3
- `apagarTudo`: `true` = modo MONITORAMENTO e relé reserva desligado

### `GET /api/config`
```json
{
  "fase": "FRANGO", "dataAlojamento": "2026-11-14", "semanaFixa": 0, "semanaAtual": 3,
  "horarios": {
    "frangoSemana1":   {"liga": "00:30", "desliga": "23:30"},
    "frangoSemana2a6": {"liga": "04:00", "desliga": "22:00"},
    "poedeira":        {"liga": "04:00", "desliga": "20:00"},
    "criaSemana1":     {"liga": "01:00", "desliga": "23:00"},
    "criaSemana2a6":   {"liga": "05:00", "desliga": "19:00"}
  },
  "transicaoMin": 30, "luz24h": true, "histerese": 2.0,
  "poedeira": {"min": 20.0, "max": 28.0},
  "potencia": {"quente": 20.0, "fria": 3.0}, "lampadasPorCircuito": 2,
  "wifi": {"apSsid": "Galinheiro-TCC", "staSsid": "", "staSenhaDefinida": false}
}
```
As senhas nunca são devolvidas.

### `POST /api/config` *(login)*
Mesmo formato do GET, **parcial** (só os campos enviados mudam). Campos extras: `senhaApp`, `wifi.apSenha`, `wifi.staSsid`, `wifi.staSenha`.
Validação no ESP32:

| Campo | Regra |
|---|---|
| `fase` | `FRANGO`, `CRIA` (pintinhas de postura, fase de cria) ou `POEDEIRA` |
| `dataAlojamento` | `AAAA-MM-DD`, ano 2020–2099 |
| `semanaFixa` | 0 (automática) a 6 |
| horários | `HH:MM`; ligar ≠ desligar |
| `transicaoMin` | 0 a 180 |
| `histerese` | 0,5 a 10 °C |
| `poedeira` | 0 a 45 °C; alto ≥ baixo + 1 |
| `potencia.*` | 0 a 500 W por lâmpada |
| `senhaApp` | 4 a 32 caracteres |
| `wifi.apSenha` | 8 a 63 caracteres |
| `wifi.staSsid` | até 32 caracteres (vazio = não conectar) |
| `wifi.staSenha` | vazia ou 8 a 63 caracteres |

Resposta: `{"ok": true, "reiniciarNecessario": false, "mensagem": "..."}`. Mudanças de Wi-Fi exigem reinício.

### `GET /api/historico?periodo=24h|7d`
```json
{"periodo": "24h", "passo": 300, "agora": 1795788600, "horaValida": true,
 "potQuenteW": 40.0, "potFriaW": 6.0,
 "pontos": [[1795702500, 267, 65, 6], ...]}
```
Cada ponto: `[epoch, temperatura×10 | null, umidade | null, flags]`. Bits de `flags`: 0–1 = saída (0 DESLIGADA, 1 QUENTE, 2 FRIA, 3 QUENTE+FRIA), 2–3 = modo (0 AUTO, 1 MANUAL, 2 MONIT.), 4 = alarme, 5 = sensor reserva, 6 = relé reserva. Em `7d` é enviado 1 ponto a cada 15 min (`passo` = 900). `potQuenteW`/`potFriaW` são as potências de cada circuito (2 lâmpadas).

### `GET /api/historico.csv`
Todo o histórico guardado (até 8 dias), separado por `;` e com vírgula decimal (abre direto no Excel em português):
`data_hora;temperatura_C;umidade_pct;saida;modo;alarme;sensor_reserva;rele_reserva`

### `GET /api/alarmes`
```json
{"agora": 1795788600, "alarmes": [
  {"tipo": "TEMPERATURA", "detalhe": "TEMP_BAIXA", "inicio": 1795780000, "fim": 1795781800,
   "emCurso": false, "interrompido": false, "duracaoS": 1800}
]}
```
Mais recente primeiro. `interrompido` = o alarme estava em curso quando a energia caiu.

### `POST /api/rtc` *(login)*
`{"epoch": 1795799400, "fuso": -180}`: `epoch` em segundos UTC (`Date.now()/1000`) e `fuso` em minutos (`-new Date().getTimezoneOffset()`; Brasília = −180). Grava a hora local no DS3231.

### `GET /api/sistema`
Versão, data de compilação, `uptime`, `motivoReset`, `memoriaLivre`, `memoriaMinima`, `fsUsado`/`fsTotal`, `registrosHistorico`, `wifi` (`apIp`, `clientes`, `staSsid`, `staConectado`, `staIp`, `rssi`, `mdns`), `reles.{quente,fria,reserva}.{acionamentos,horas}`, `sensores` (`ds18b20`, `dht22`, `diferenca`, `alertaDiferenca` se > 2 °C, `emUso`) e `rtc` (`presente`, `horaValida`, `temperatura`).

### `POST /api/reiniciar` *(login)*
Grava o histórico pendente e os contadores e reinicia o ESP32.

### Acesso pelo Bluetooth (BLE)

A mesma API (mesmos caminhos, corpos e respostas) é oferecida por um serviço GATT próprio. O dispositivo se anuncia como **`AviControl-XXXX`**.

| Item | UUID | Propriedade |
|---|---|---|
| Serviço | `7a1c0001-3b2e-4c8f-9d10-5a7e6c0a1b01` | |
| REQ (requisição) | `7a1c0002-3b2e-4c8f-9d10-5a7e6c0a1b01` | write |
| RESP (resposta) | `7a1c0003-3b2e-4c8f-9d10-5a7e6c0a1b01` | notify |

- Mensagens maiores que um pacote vão em **quadros**: `[flags][seq][dados...]`, em que `flags` bit 0 = último quadro e `seq` = 0, 1, 2...
- **Requisição** (escrita em REQ): `{"id":7,"m":"GET","p":"/api/historico?periodo=24h","b":{...},"t":"token"}` (`b` = corpo do POST; `t` = token do login).
- **Resposta** (notificações em RESP): uma linha de cabeçalho `{"id":7,"s":200,"tipo":"application/json; charset=utf-8"}`, uma quebra de linha `\n` e o corpo, idêntico ao da API HTTP.
- O ESP32 atende uma requisição por vez; o aplicativo faz fila, confere `id` e `seq` e repete o pedido se um quadro se perder.
- Uma conexão Bluetooth por vez. O Wi-Fi continua funcionando ao mesmo tempo.

### Exemplo com `curl`
```bash
TOKEN=$(curl -s -X POST http://192.168.4.1/api/login -H 'Content-Type: application/json' \
        -d '{"senha":"avicontrol"}' | sed 's/.*"token":"\([^"]*\)".*/\1/')
curl -s http://192.168.4.1/api/estado
curl -s -X POST http://192.168.4.1/api/controle -H "X-Token: $TOKEN" \
     -H 'Content-Type: application/json' -d '{"modo":"MANUAL","saida":"QUENTE"}'
```

## 9. Display, serial e botões

### OLED
```
07:50 AUTOMATICO
26.7 C            (texto grande; "-- C" sem leitura)
UR: 65 %          ("RESERVA" à direita quando usa o DHT22)
Luz: FRIA
ALERTA: TEMP. BAIXA   (ou "ALERTA: TEMP. ALTA" / "ALERTA: SENSOR"; só quando há alarme)
```

### Serial (115200)
Uma linha por ciclo (2 s): `HH:MM;temperatura;umidade;MODO;SAIDA`
```
07:50;26.69;65;AUTOMATICO;FRIA
```
Sem leitura, o campo vira `--`. Mensagens informativas começam com `#`.

No **modo simulação**, a serial aceita comandos de uma letra: `d` alterna a falha do DS18B20, `h` alterna a falha do DHT22, `+`/`-` sobem ou descem a temperatura ambiente simulada em 2 °C.

### Botões
- **MODO**: AUTOMÁTICO → MANUAL → MONITORAMENTO → AUTOMÁTICO.
- **SELEÇÃO**: se o alarme estiver tocando, **silencia**; caso contrário, no modo MANUAL, percorre DESLIGADA → QUENTE → FRIA → QUENTE+FRIA.

## 10. Testes unitários

A lógica de decisão (`src/controle.cpp`) não depende do Arduino e é testada no computador:

```bash
pio test -e native
```

Cobertura: faixas por semana, avanço da semana pela data, datas, horários que passam da meia-noite, transição, regra 24 h com histerese (incluindo faixa estreita e salto de temperatura), regra 24 h desligada, falta de temperatura, falta de hora, modos, sensor principal/reserva e leituras absurdas, média móvel, alarme (bipe, silenciar e rearmar), proteção de 30 s dos relés (inclusive com estouro do `millis()`), simulação e validação.

> O ambiente `native` precisa de um compilador C++ instalado no computador (no Windows: MinGW-w64/MSYS2, com `g++` no PATH; no Linux/macOS, o `g++`/`clang` do sistema).

## 11. Roteiro de testes de bancada

Deixe a serial aberta (`pio device monitor`) e o aplicativo aberto no celular. Lembre que cada relé respeita **30 s** entre trocas.

### T1. Boot com relés desligados
1. Com as lâmpadas ligadas aos relés, aperte o botão EN (reset).
2. **Esperado:** nenhum relé "estala" durante o boot; as lâmpadas só acendem depois do primeiro ciclo, conforme a regra.

### T2. Aquecer e resfriar o sensor (troca de lâmpadas pela temperatura)
1. Modo AUTOMÁTICO, regra 24 h ligada. Fixe a semana em Config. para que a faixa fique perto da temperatura ambiente (ex.: poedeira com 24–27 °C).
2. Segure o DS18B20 na mão (ou use um copo com água morna) até passar do limite alto.
   **Esperado:** "ACIMA DA FAIXA", saída **FRIA**, motivo "esfriando até X °C", alarme TEMPERATURA com bipe.
3. Silencie pelo botão SELEÇÃO. **Esperado:** som para, aviso visual continua.
4. Coloque a sonda em água fria (ou gelo) até ficar abaixo do limite baixo.
   **Esperado:** saída **QUENTE**, motivo "aquecendo até X °C" (= limite baixo + H, limitado ao alto); o alarme volta a bipar porque, ao passar pela faixa, ele rearmou.
5. Deixe voltar à temperatura ambiente. **Esperado:** a saída só volta a seguir o horário depois de alcançar o alvo da histerese; o alarme se apaga e rearma sozinho.

### T3. Desconectar o DS18B20
1. Solte o fio DATA do DS18B20.
2. **Esperado (≤ 4 s):** Monitor mostra "DHT22 (reserva)", OLED mostra "RESERVA", controle continua com a temperatura do DHT22.
3. Solte também o DHT22. **Esperado:** "-- C", "ALERTA: SENSOR", saída de horário (QUENTE fora do horário).
4. Reconecte os dois. **Esperado:** volta ao DS18B20 sozinho e o alarme rearma.

### T4. Queda de energia (hora e modo)
1. Em Config., acerte o relógio pela hora do celular. No Controle, escolha MANUAL → FRIA.
2. Desligue a alimentação por 1 minuto e religue.
3. **Esperado:** hora correta no OLED (vinda do DS3231), modo MANUAL e saída FRIA mantidos, configuração igual. O alarme que estava em curso aparece como "interrompido" no histórico.

### T5. Programa de luz e meia-noite
1. Desligue a regra 24 h. Configure o horário da fase em uso como liga 18:00 / desliga 06:00 e transição de 30 min.
2. Acerte o relógio (pela API `/api/rtc`, por exemplo) para 17:59, 18:00, 18:30, 05:30 e 06:00.
3. **Esperado:** DESLIGADA, QUENTE, FRIA, QUENTE e DESLIGADA (lembre dos 30 s de proteção entre trocas).

### T6. MONITORAMENTO e Apagar tudo
1. Toque em "Apagar tudo". **Esperado:** modo MONITORAMENTO, lâmpadas e relé reserva desligados (respeitando os 30 s), alarme continua funcionando.

### T7. Wi-Fi não afeta o controle
1. Com o sistema aquecendo ou esfriando, desligue o Wi-Fi do celular ou afaste-se.
2. **Esperado:** a serial continua imprimindo uma linha a cada 2 s, e os relés e o alarme continuam respondendo à temperatura.

### T9. Aplicativo publicado + Bluetooth
1. Publique a pasta `data/` (seção 5.1) e abra o endereço no Chrome do Android **sem** estar perto do equipamento.
   **Esperado:** abre a tela **Conectar**; "Ver demonstração" mostra todas as telas funcionando.
2. Instale o app (Instalar app) e coloque o celular em modo avião. **Esperado:** o app ainda abre (modo offline).
3. Desligue o modo avião, ligue o Bluetooth, aproxime-se e toque em "Procurar equipamento". Escolha `AviControl-XXXX`.
   **Esperado:** selo **Bluetooth** no topo; Monitor com os valores reais (iguais ao OLED).
4. Troque o modo para MANUAL → FRIA (pede a senha). **Esperado:** o relé troca (respeitando os 30 s).
5. Abra Histórico e "Exportar CSV". **Esperado:** gráfico carregado e arquivo CSV baixado pelo Bluetooth.
6. Afaste-se até a conexão cair e volte. **Esperado:** faixa "Bluetooth desconectado. Reconectando..." e reconexão automática; o controle **não para** em nenhum momento (confira a serial).

### T8. Teste completo sem sensores (simulação)
1. Grave o ambiente `esp32dev_simulacao`. A faixa amarela "MODO SIMULAÇÃO" aparece no aplicativo.
2. Com as halógenas (QUENTE) ligadas a temperatura simulada sobe (equilíbrio ≈ ambiente + 20 °C); com os LEDs (FRIA) ela desce em direção a ≈ ambiente + 2,5 °C.
3. Use `d` / `h` na serial para simular a falha dos sensores e `+` / `-` para mudar o ambiente.

## 12. Decisões de projeto

Decisões tomadas onde o pedido estava ambíguo (sempre na opção mais segura):

1. **Primeira troca de relé após o boot é imediata.** A proteção de 30 s vale a partir da primeira troca. Assim a luz não fica 30 s apagada ao ligar; todas as trocas seguintes, inclusive para desligar, respeitam os 30 s.
2. **Sem hora válida no RTC** (bateria acabou, RTC ausente): o automático controla **só pela temperatura** (como a regra 24 h, com QUENTE quando dentro da faixa), mesmo que a regra 24 h esteja desligada, porque não há como seguir o horário. Sem hora, a semana do lote fica na **última semana conhecida** (gravada na flash) ou na semana fixa.
3. **Data de alojamento não definida:** no primeiro uso com hora válida, é considerada **hoje** (semana 1). O usuário deve ajustar em Config.
4. **Botão SELEÇÃO com alarme tocando:** o primeiro aperto **silencia** o alarme; só depois ele volta a percorrer as saídas manuais.
5. **Alarme silenciado que muda de tipo** (ex.: de temperatura para sensor) continua silenciado; o rearme acontece só quando a temperatura volta à faixa.
6. **Relé reserva** não é gravado na flash: começa **sempre desligado** ao ligar o equipamento. "Apagar tudo" também o desliga.
7. **Configuração recebida com erro** (Preferences corrompidas ou de outra versão) é descartada e volta-se ao padrão.
8. **Wi-Fi:** mudanças de senha/rede valem depois de reiniciar (aplicar na hora derrubaria a conexão do próprio celular). A reconexão à rede da propriedade é tentada a cada 60 s, porque tentativas contínuas atrapalham o ponto de acesso.
9. **Segurança:** HTTP simples, protegido pela senha WPA2 do ponto de acesso e pela senha do aplicativo; a leitura é livre, como pedido. As senhas não são devolvidas pela API. Há bloqueio de 1 min após 5 senhas erradas. Para um produto, seria preciso HTTPS.
10. **Histórico:** gravado em blocos de 30 min (perda máxima de 30 min de histórico em queda de energia); 8 dias de capacidade para garantir os 7 dias pedidos. Na visão de 7 dias, o gráfico usa 1 ponto a cada 15 min para economizar memória; o CSV traz todos os pontos. O tempo ligado/kWh do histórico é uma **estimativa** pelos registros; os contadores exatos ficam na tela Sistema.
11. **Hora local:** o RTC guarda a hora local (sem fuso). O acerto pelo celular converte a hora do aparelho para a hora local.
12. **Potência padrão do LED:** 3 W por lâmpada (valor típico de LED G4); ajuste no aplicativo conforme a etiqueta.
13. **Alarme exatamente nos limites:** temperatura igual ao limite (ex.: 26,0 °C com faixa 26–29) é considerada **dentro** da faixa.
14. **Display:** mostra o estado **real** dos relés (que pode atrasar até 30 s em relação ao desejado por causa da proteção).
15. **Senhas padrão:** Wi-Fi `galinha123` (WPA2 exige 8+ caracteres) e aplicativo `avicontrol`. Troque no primeiro acesso.
16. **App publicado usa Bluetooth, não Wi-Fi:** navegadores bloqueiam páginas HTTPS conversando com `http://192.168.4.1`. Por isso o app publicado conecta por Bluetooth (Web Bluetooth) e, para o Wi-Fi, abre a cópia do app servida pelo próprio ESP32.
17. **Um só código para os dois apps:** a pasta `data/` é gravada no ESP32 e também publicada. O app descobre sozinho onde está: se `/api/estado` responde no mesmo endereço, usa o Wi-Fi; senão, mostra a tela Conectar.
18. **Segurança do Bluetooth:** a leitura é livre (como no Wi-Fi) e os comandos exigem a senha do aplicativo. A conexão BLE não é criptografada (protótipo); um produto deveria usar pareamento com PIN.
19. **iPhone:** o Safari não tem Web Bluetooth. No iPhone, use o navegador Bluefy ou o modo Wi-Fi.
20. **Partição `huge_app`:** sem atualização pelo ar (OTA), que o projeto não usa, para caber Wi-Fi + Bluetooth com folga.
21. **Modo demonstração** roda no próprio celular, com a mesma regra de controle simplificada (histerese, horário, alarme), 6× mais rápido que o real, para apresentações do TCC sem o equipamento.
22. **Pintinhas de postura (fase de cria):** nome adotado porque "cria" é o termo da avicultura para as 6 primeiras semanas das futuras poedeiras (os pintinhos de frango já estão na categoria "Frango de corte"). Temperatura: mesma curva da Tabela 1. Luz: programa próprio, editável, com sugestão inicial de 01:00–23:00 na 1ª semana e 05:00–19:00 da 2ª à 6ª.
23. **Atualização da configuração salva:** o firmware novo (configuração versão 2) lê a configuração gravada pelo firmware anterior (versão 1), converte e regrava, sem perder modo, horários, senhas nem Wi-Fi.
