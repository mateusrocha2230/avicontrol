// Todos os textos da interface. Português do Brasil, termos do TCC.
// Lâmpadas halógenas: no frango até a 3ª semana a temperatura também as comanda.

import type { Fase, Fonte, Modo, Saida } from './api/tipos';

export const T = {
  produto: 'Galinheiro TCC',
  subtitulo: 'Controlador de iluminação',

  telas: {
    visao: 'Visão geral',
    iluminacao: 'Iluminação',
    lote: 'Lote',
    aparelho: 'Aparelho',
    limites: 'Limites',
  },
  navegacao: 'Telas do painel',

  semDado: '--',

  // ---------- Faixa de estado ----------
  demonstracao: 'Demonstração com dados simulados',
  demonstracaoDetalhe:
    'Nenhum controlador conectado. As leituras seguem a mesma lógica do firmware.',
  semContato: 'Sem contato com o controlador',
  semContatoDetalhe:
    'Tentando de novo a cada 2 s. Confira se o celular está na rede Galinheiro-TCC.',
  procurando: 'Procurando o controlador',
  falhaSensores: 'Falha nos dois sensores de temperatura',
  falhaSensoresDetalhe: 'O DS18B20 e o DHT11 não responderam.',
  tempAlta: (valor: string, limite: string) =>
    `Temperatura acima da faixa: ${valor} (máximo ${limite})`,
  tempBaixa: (valor: string, limite: string) =>
    `Temperatura abaixo da faixa: ${valor} (mínimo ${limite})`,
  instrucaoSilenciar: 'Pressione SELEÇÃO no controlador para silenciar.',
  silenciado: 'Som silenciado. O aviso continua até a temperatura voltar à faixa.',
  sensorReserva: 'Usando o sensor reserva DHT11',
  sensorReservaDetalhe: 'O DS18B20 não respondeu. A leitura tem precisão de ±2 °C.',
  relogioInvalido: 'Relógio sem hora válida',
  relogioInvalidoDetalhe:
    'Acerte a hora na tela Aparelho. O programa de luz depende dela.',

  // ---------- Visão geral ----------
  temperatura: 'Temperatura',
  faixaConforto: 'Faixa de conforto',
  posicaoNaFaixa: {
    dentro: 'Dentro da faixa',
    abaixo: 'Abaixo da faixa',
    acima: 'Acima da faixa',
  },
  sensor: 'Sensor',
  umidade: 'Umidade',
  luzAgora: 'Luz acesa agora',
  modo: 'Modo',
  faseLote: 'Fase do lote',
  proximaTroca: 'Próxima troca de luz',
  programaForaDeUso: (modo: string) => `Programa fora de uso no modo ${modo}`,
  lcd: 'Display do controlador',
  horaAparelho: 'Hora do aparelho',
  atualizadoAs: 'Atualizado às',

  // ---------- Iluminação ----------
  modoOperacao: 'Modo de operação',
  explicacaoModo: {
    AUTOMATICO: 'Liga e desliga as luzes pelo programa da fase. No frango até a 3ª semana, também pela temperatura.',
    MANUAL: 'A saída escolhida abaixo fica acesa. Também muda pelo botão SELEÇÃO.',
    MONITORAMENTO: 'Lâmpadas desligadas. O aparelho só mede, mostra e alerta.',
  } satisfies Record<Modo, string>,
  saidaManual: 'Saída manual',
  saidaVale: 'Ao escolher uma saída, o modo passa para Manual.',
  friaDemonstracao: 'Demonstração: o relé da lâmpada fria fica desligado.',
  programaHoje: 'Programa de luz de hoje',
  luzDas: (inicio: string, fim: string, horas: string) =>
    `Luz das ${inicio} às ${fim} (${horas}). Luz quente nos primeiros e nos últimos 30 min.`,
  legenda: { escuro: 'Apagada', quente: 'Luz quente', fria: 'Luz fria', agora: 'Agora' },
  notaTemperatura: 'Nesta fase a temperatura não muda as luzes. Ela só gera aviso.',
  notaAquecimento:
    'Até a 3ª semana a temperatura tem prioridade: abaixo do mínimo as duas luzes acendem para aquecer; acima do máximo apagam.',
  aquecendo: 'Aquecendo os pintinhos',

  // ---------- Lote ----------
  fase: 'Fase',
  semana: 'Semana do lote',
  aplicar: 'Aplicar',
  tabela1: 'Faixa de conforto do frango por semana (Tabela 1)',
  quadro3: 'Programa de luz por fase (Quadro 3)',
  colSemana: 'Semana',
  colFaixa: 'Faixa de conforto',
  colAtual: 'Lote',
  atual: 'Atual',
  colFase: 'Fase',
  colLuz: 'Luz acesa',
  colHoras: 'Horas',
  colAlarme: 'Faixa de alarme',
  definidoNoFirmware:
    'Horários, transição de 30 min e faixa das poedeiras são definidos no firmware.',
  quadro3Linhas: [
    ['Frango, 1ª semana', '00:30 às 23:30', '23 h', '32 a 35 °C'],
    ['Frango, 2ª a 6ª semana', '04:00 às 22:00', '18 h', 'Tabela 1'],
    ['Poedeira em produção', '04:00 às 20:00', '16 h', '20 a 28 °C'],
  ],

  // ---------- Limites de temperatura ----------
  limites: {
    titulo: 'Temperatura máxima por semana',
    explicacao: 'Escolha a temperatura máxima de cada semana do frango e da fase postura. A mínima é fixa (ABREU, 2019).',
    semana: (n: number) => `${n}ª semana`,
    postura: 'Postura',
    minima: (v: string) => `mínima fixa: ${v} °C`,
    salvar: 'Salvar',
    restaurar: 'Restaurar padrão',
    salvo: 'Limites salvos no controlador.',
    recusado: 'O controlador recusou os valores',
    recusadoDetalhe: 'Use de 10 a 45 °C, acima da mínima. Nada foi alterado.',
    semLeitura: 'Não foi possível ler os limites do controlador',
    semLeituraDetalhe: 'Confira a conexão com a rede Galinheiro-TCC.',
    nota: 'Valores de 10 a 45 °C, de 0,5 em 0,5, maiores que a mínima. Aceita ponto ou vírgula.',
    erro: {
      invalido: 'Digite um número.',
      foraDaFaixa: 'Use de 10 a 45 °C.',
      menorQueMinima: 'A máxima precisa ser maior que a mínima.',
      passo: 'Use passos de 0,5 °C (ex.: 28 ou 28,5).',
    },
  },

  // ---------- Aparelho ----------
  relogio: 'Relógio',
  horaCelular: 'Hora do celular',
  diferenca: 'Diferença',
  semDiferenca: 'Sem diferença',
  adiantado: (n: number) => `Aparelho ${n} min adiantado`,
  atrasado: (n: number) => `Aparelho ${n} min atrasado`,
  usarHoraCelular: 'Usar a hora do celular',
  acertarManual: 'Hora para enviar',
  enviarHora: 'Enviar hora',
  notaRelogio: 'O relógio DS1302 pode atrasar ou adiantar alguns minutos por mês.',
  sensores: 'Sensores',
  leituraEmUso: 'Temperatura em uso',
  umidadeDht: 'Umidade (DHT11)',
  conexao: 'Conexão',
  endereco: 'Endereço',
  origemDados: 'Dados',
  origemAparelho: 'Controlador na rede Galinheiro-TCC',
  origemDemonstracao: 'Demonstração',
  versaoApi: 'Versão da API',
  paginaSimples: 'Página simples',
  abrirPaginaSimples: 'Abrir /simples',
  pecas: 'Peças e ligações',
  colPeca: 'Peça',
  colLigacao: 'Ligação',
  pecasLinhas: [
    ['ESP32 DevKit (ESP-WROOM-32, 30 pinos)', '—'],
    ['DS18B20, sensor principal (±0,5 °C)', 'GPIO4, resistor de 4,7 kΩ ao 3V3'],
    ['DHT11 (KY-015): umidade e temperatura reserva (±2 °C)', 'GPIO27'],
    ['Relógio DS1302 com bateria', 'DAT GPIO19, CLK GPIO18, RST GPIO23'],
    ['LCD 16x2 I2C (PCF8574, 0x27)', 'SDA GPIO21, SCL GPIO22'],
    ['Relé da luz quente / luz fria / reserva', 'GPIO26 / GPIO25 / GPIO33'],
    ['Botões MODO / SELEÇÃO (pull-up interno)', 'GPIO32 / GPIO14'],
    ['Buzzer via BC547', 'GPIO13'],
    ['Lâmpadas', 'LED G4 12 V quente (2.700–3.000 K) e fria (6.000–6.500 K)'],
  ],
  notaReserva: 'O relé reserva fica sempre desligado.',

  // ---------- Demonstração ----------
  demoTitulo: 'Controles da demonstração',
  demoBotoes: 'Botões do controlador',
  botaoModo: 'MODO',
  botaoSelecao: 'SELEÇÃO',
  demoCenario: 'Cenário dos sensores',
  cenarios: {
    normal: 'Temperatura normal',
    abaixo: 'Temperatura abaixo da faixa',
    acima: 'Temperatura acima da faixa',
    semDs18b20: 'Desconectar o DS18B20',
    semSensores: 'Falha nos dois sensores',
  },
  demoHora: 'Hora simulada',
  demoAplicarHora: 'Mudar a hora',

  // ---------- Erros ----------
  erroComando: 'O comando não chegou ao controlador. Tente de novo.',
};

export const NOME_MODO: Record<Modo, string> = {
  AUTOMATICO: 'Automático',
  MANUAL: 'Manual',
  MONITORAMENTO: 'Monitoramento',
};

export const NOME_SAIDA: Record<Saida, string> = {
  DESLIGADA: 'Desligada',
  QUENTE: 'Quente',
  FRIA: 'Fria',
  'QUENTE+FRIA': 'Quente + fria',
};

/** Nome da luz acesa, para leitura ("Luz fria", "Apagadas"). */
export const LUZ_ACESA: Record<Saida, string> = {
  DESLIGADA: 'Apagadas',
  QUENTE: 'Luz quente',
  FRIA: 'Luz fria',
  'QUENTE+FRIA': 'Luz quente e luz fria',
};

export const NOME_FASE: Record<Fase, string> = {
  FRANGO: 'Frango de corte',
  POSTURA: 'Poedeira em produção',
};

export const NOME_FONTE: Record<Fonte, string> = {
  DS18B20: 'DS18B20',
  DHT11: 'DHT11 (reserva, ±2 °C)',
  NENHUMA: 'Nenhum sensor respondendo',
};
