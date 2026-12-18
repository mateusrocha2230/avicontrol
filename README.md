# Galinheiro TCC: controlador de iluminação e monitoramento de temperatura

Controlador para galinheiro com ESP32. Liga a luz quente e a luz fria pelo
programa de luz da fase do lote e pela hora do relógio, mede temperatura e
umidade e avisa (buzzer, LCD e painel) quando a temperatura sai da faixa de
conforto da fase.

No modo Automático as luzes seguem só o programa de luz da fase. A temperatura
gera aviso, mas não muda as lâmpadas. A temperatura máxima de cada semana é
editável (tela Limites do painel ou `/config`); a mínima é fixa.

A lâmpada fria queimou: com `FRIA_SO_DEMONSTRACAO 1` no firmware, o relé dela
(D25) nunca liga. A saída "Fria" continua no painel, só como demonstração.

```
firmware/galinheiro_tcc/galinheiro_tcc.ino   firmware (IDE Arduino 2)
firmware/galinheiro_tcc/data/                painel compilado, gravado no LittleFS (gerado; não editar)
app/                                         painel web: React 19 + Vite + TypeScript + Astryx
.github/workflows/pages.yml                  publica a demonstração no GitHub Pages
```

## Como funciona o painel

- O ESP32 cria a rede Wi-Fi **Galinheiro-TCC** (senha `ifrn2026`) e serve o
  painel em **http://192.168.4.1**, sem internet. Os arquivos do painel ficam
  no LittleFS do ESP32.
- O painel lê `GET /api/estado` a cada 2 s e envia os comandos pelas rotas do
  firmware (`/modo`, `/saida`, `/fase`, `/hora`) com `json=1`.
- Se o LittleFS não estiver gravado, `http://192.168.4.1/` mostra a página
  simples de antes. Ela também fica sempre disponível em
  `http://192.168.4.1/simples`.
- O mesmo painel é publicado no GitHub Pages em **modo demonstração**, com
  dados simulados pela mesma lógica do firmware. Um site https não consegue
  falar com o ESP32, por isso lá ele nunca controla o aparelho.

## 1. Preparar a IDE Arduino 2 (uma vez)

1. Instale a placa: **Ferramentas > Placa > Gerenciador de placas**, procure
   **esp32** (Espressif Systems) e instale. Testado com a versão 4.0.0.
2. Instale as bibliotecas em **Ferramentas > Gerenciar bibliotecas**:
   OneWire, DallasTemperature, DHT sensor library (Adafruit),
   LiquidCrystal I2C (Frank de Brabander) e Rtc by Makuna.
   `WebServer`, `LittleFS` e `Preferences` já vêm com a placa ESP32.
3. Instale o plugin **arduino-littlefs-upload**:
   1. Baixe o arquivo `.vsix` mais recente em
      https://github.com/earlephilhower/arduino-littlefs-upload/releases
   2. Feche a IDE.
   3. Crie a pasta `C:\Users\<seu usuário>\.arduinoIDE\plugins\` (se não
      existir) e copie o `.vsix` para dentro dela.
   4. Abra a IDE de novo.

## 2. Compilar o painel (precisa do Node.js 20 ou mais novo)

```bash
cd app
npm ci
npm run build:esp
```

O comando compila o painel, gera um `.gz` de cada arquivo e copia só os `.gz`
para `firmware/galinheiro_tcc/data/`. No fim, mostra o tamanho de cada
arquivo e o total. O limite é 400 KB; acima disso o comando falha.

Os arquivos de `firmware/galinheiro_tcc/data/` já vêm no repositório. Só é
preciso rodar este passo depois de mudar o painel.

## 3. Gravar o firmware

1. Abra `firmware/galinheiro_tcc/galinheiro_tcc.ino` na IDE.
2. Em **Ferramentas**, escolha:
   - Placa: **ESP32 Dev Module**
   - Partition Scheme: **Default 4MB with spiffs (1.2MB APP/1.5MB SPIFFS)**
   - Porta: a porta COM do ESP32
3. Clique em **Carregar**. O firmware ocupa cerca de 1,08 MB (82 % dos 1,2 MB).

## 4. Gravar o LittleFS (arquivos do painel)

1. Feche o **Monitor Serial** (ele ocupa a porta).
2. Pressione **Ctrl+Shift+P** e escolha
   **Upload LittleFS to Pico/ESP8266/ESP32**.
3. Espere a mensagem de conclusão. O plugin grava a pasta `data/` que está ao
   lado do `.ino`.

O firmware e o LittleFS são gravados separadamente: trocar um não apaga o
outro. Depois de mudar só o painel, basta repetir os passos 2 e 4.

## 5. Abrir o painel

1. No celular, conecte-se à rede **Galinheiro-TCC** (senha `ifrn2026`).
   O celular pode avisar que a rede não tem internet; mantenha a conexão.
2. Abra **http://192.168.4.1** no navegador (com `http`, não `https`).
3. Para a página simples, abra **http://192.168.4.1/simples**.

## App para Windows (funciona sem internet)

Pasta `desktop/`. É um programa do Windows (Electron) com o mesmo painel em
formato de janela: medidor de temperatura, lâmpadas acesas, modo e saída manual,
display do controlador, programa de luz do dia, lote e relógio. Ele fala com o
ESP32 pela rede **Galinheiro-TCC**, pelas mesmas rotas do firmware, sem precisar
de internet e sem mudar nada no firmware.

Usar:

1. Instale com `Galinheiro-TCC-Instalar.exe` ou rode direto o
   `Galinheiro-TCC-Portatil.exe` (não instala nada).
2. Ligue o controlador. No app, clique em **Conectar à rede Galinheiro-TCC**
   (ou conecte pelo Wi-Fi do Windows, senha `ifrn2026`).
3. O painel aparece sozinho e se atualiza a cada 2 s. Se o controlador não
   estiver por perto, **Ver demonstração** mostra dados simulados.

Gerar os executáveis (precisa de internet só nesta etapa):

```
cd desktop
npm install
npm run dist
```

Os arquivos saem em `desktop/instalador/`. O Windows pode mostrar o aviso do
SmartScreen porque o programa não tem assinatura digital: clique em
**Mais informações** e depois em **Executar assim mesmo**.

Para testar sem o ESP32, aponte o app para outro endereço:
`set GALINHEIRO_URL=http://localhost:8099` antes de `npm start`.

## Publicar a demonstração no GitHub Pages

Uma vez: no GitHub, **Settings > Pages > Source: GitHub Actions**. Depois,
cada push na `main` roda os testes e publica o painel em modo demonstração em
`https://<usuário>.github.io/<repositório>/`.

Para gerar o mesmo site localmente: `npm run build:pages` (saída em
`app/dist-pages/`).

## Desenvolvimento do painel

```bash
cd app
npm run dev          # painel em modo demonstração (sem aparelho)
npm test             # testes do simulador (Vitest)
npm run build        # verificação de tipos + build
npm run tema         # recompila o tema depois de mudar src/themes/avicontrol/
```

Para testar com o aparelho real no computador, conecte o computador à rede
Galinheiro-TCC e rode `ESP=http://192.168.4.1 npm run dev`: o Vite repassa
`/api/estado` e os comandos ao ESP32.

Organização de `app/src/`:

| Pasta ou arquivo | O que tem |
|---|---|
| `api/tipos.ts` | Tipo `Estado`, igual ao JSON de `/api/estado` |
| `api/dispositivo.ts` | Leitura de `/api/estado` e comandos com `json=1` |
| `api/demonstracao.ts` | Mesma interface, com dados do simulador |
| `api/useControlador.ts` | Escolha da conexão, leitura a cada 2 s, comandos |
| `demo/simulador.ts` | Porta da lógica do firmware (mesmos nomes de função) |
| `telas/` | Visão geral, Iluminação, Lote, Aparelho |
| `componentes/` | Peças que o Astryx não tem (régua da faixa, linha do tempo, LCD, barra inferior, tabela, campo de hora) |
| `textos.ts` | Todos os textos da interface |
| `themes/avicontrol/` | Tema: parte do `neutral` do Astryx e muda cor, fonte e raio |
| `tema.css` | CSS dos componentes próprios, na camada `app` |

## API do firmware

`GET /api/estado` devolve (`Cache-Control: no-store`):

```json
{
  "versao": "2.0",
  "hora": "14:32", "data": "15/12/2026", "horaValida": true,
  "modo": "AUTOMATICO",
  "saidaAtual": "FRIA",
  "saidaManual": "DESLIGADA",
  "fase": "FRANGO", "semana": 3,
  "temperatura": 27.31, "umidade": 62,
  "fonte": "DS18B20",
  "faixa": { "min": 26, "max": 29 },
  "programa": { "inicio": "04:00", "fim": "22:00", "transicao": 30 },
  "alarme": { "ativo": false, "tipo": "NENHUM", "silenciado": false },
  "lcd": ["14:32 AUTO 27.3C", "UR 62% FRIA"]
}
```

`temperatura` e `umidade` vêm como `null` quando o sensor não responde.

| Rota | Parâmetros | Efeito |
|---|---|---|
| `/modo` | `m` = 0 Automático, 1 Manual, 2 Monitoramento | Troca o modo |
| `/saida` | `s` = 0 desligada, 1 quente, 2 fria, 3 as duas | Grava a saída manual (vale no modo Manual) |
| `/fase` | `f` = 0 frango, 1 poedeira; `sem` = 1 a 6 | Troca a fase e a semana do lote |
| `/hora` | `h` = 0 a 23, `min` = 0 a 59; opcionais `a` (ano), `mes`, `d`, `s` | Acerta o relógio DS1302 (com data, se vier) |
| `/silenciar` | | Silencia o buzzer enquanto durar o alarme |
| `/limites` | `m1` a `m6`, `mp` (°C, ponto ou vírgula) | Grava as máximas; 303 para `/config?ok=1` ou `?erro=1` (com `json=1`, JSON) |
| `/padrao` | | Volta às máximas de fábrica |
| `/config` | | Página com as máximas atuais |

Com `json=1`, as rotas respondem `{"ok":true}`; sem ele, voltam para `/`.
`/hora` responde `400 {"ok":false,"erro":"..."}` se `h` ou `min` faltar ou não
for número.
