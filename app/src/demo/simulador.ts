// Porta da lógica do firmware (firmware/galinheiro_tcc/galinheiro_tcc.ino)
// para a demonstração. As funções têm os mesmos nomes e a mesma regra do .ino.
// Só os sensores são simulados; a temperatura simulada não depende das luzes.

import type { Estado, Fase, Limites, Modo, Saida, TipoAlarme } from '../api/tipos';
import { FASES, MODOS, SAIDAS } from '../api/tipos';
import { MAXIMAS_PADRAO, validarLimites } from '../limites';

// enum Modo  { AUTOMATICO, MANUAL, MONITORAMENTO };
// enum Saida { NENHUMA, QUENTE, FRIA, AMBAS };
// enum Fase  { FRANGO, POSTURA };
export const AUTOMATICO = 0, MANUAL = 1, MONITORAMENTO = 2;
export const NENHUMA = 0, QUENTE = 1, FRIA = 2, AMBAS = 3;
export const FRANGO = 0, POSTURA = 1;

export interface Programa {
  inicioLuz: number; // minutos contados a partir de 00:00
  fimLuz: number;
  transicao: number; // minutos de luz quente no começo e no fim do período
  tempMin: number;
  tempMax: number;
}

// Faixa de conforto para frangos por semana de vida (ABREU, 2019).
export const faixaFrango: [number, number][] = [
  [32, 35], [29, 32], [26, 29], [23, 26], [20, 23], [19, 21],
];

const MODO_LCD = ['AUTO', 'MAN ', 'MON '];
const SAIDA_LCD = ['DESL', 'QUENTE', 'FRIA', 'AMBAS'];

export type Cenario = 'normal' | 'abaixo' | 'acima' | 'semDs18b20' | 'semSensores';

const constrain = (v: number, a: number, b: number) => Math.min(b, Math.max(a, v));
const dois = (n: number) => String(n).padStart(2, '0');

export function noIntervalo(m: number, a: number, b: number): boolean {
  if (a <= b) return m >= a && m < b;
  return m >= a || m < b; // intervalo que passa da meia-noite
}

export interface OpcoesSimulador {
  /** Hora "real" de referência; nos testes é fixa. */
  agora?: () => number;
  /** Fonte de aleatoriedade (0 a 1); nos testes devolve 0,5. */
  aleatorio?: () => number;
}

export class Simulador {
  // ---------- Estado (mesmos nomes do firmware) ----------
  modo = AUTOMATICO;
  saidaManual = NENHUMA;
  saidaAtual = NENHUMA;
  fase = FRANGO;
  semanaLote = 1;
  tempPostMin = 20.0;
  tempPostMax = MAXIMAS_PADRAO.postura;
  maxFrango = [...MAXIMAS_PADRAO.semanas]; // máxima por semana, alterável como no firmware
  temperatura = NaN;
  umidade = NaN;
  sensorDsOk = false;
  alarme = false;
  silenciado = false;
  ciclo = 0;
  lcdL1 = '';
  lcdL2 = '';

  // ---------- Simulação ----------
  cenario: Cenario = 'normal';
  private aquecendo = false;
  private quenteDemais = false;
  private tempAmbiente = NaN; // temperatura "real" do galinheiro simulado
  private umidAmbiente = 62;
  private deslocamentoMs = 0; // diferença entre o relógio simulado e o real
  private readonly agora: () => number;
  private readonly aleatorio: () => number;

  constructor(opcoes: OpcoesSimulador = {}) {
    this.agora = opcoes.agora ?? (() => Date.now());
    this.aleatorio = opcoes.aleatorio ?? Math.random;
    this.tempAmbiente = this.alvoDoCenario();
    this.loop();
  }

  // ---------- Programa de luz ----------
  programaAtual(): Programa {
    let inicioLuz: number, fimLuz: number, tempMin: number, tempMax: number;
    if (this.fase === FRANGO) {
      if (this.semanaLote <= 1) { inicioLuz = 30; fimLuz = 23 * 60 + 30; } // 23 h de luz
      else { inicioLuz = 4 * 60; fimLuz = 22 * 60; }                       // 18 h de luz
      const i = constrain(this.semanaLote, 1, 6) - 1;
      tempMin = faixaFrango[i][0];
      tempMax = this.maxFrango[i];
    } else {
      inicioLuz = 4 * 60; fimLuz = 20 * 60;                               // 16 h de luz
      tempMin = this.tempPostMin;
      tempMax = this.tempPostMax;
    }
    return { inicioLuz, fimLuz, transicao: 30, tempMin, tempMax };
  }

  // LED quente nos primeiros e últimos 30 min do período de luz, LED frio no meio
  saidaAutomatica(m: number): number {
    const p = this.programaAtual();
    if (!noIntervalo(m, p.inicioLuz, p.fimLuz)) return NENHUMA;
    const fimAmanhecer = (p.inicioLuz + p.transicao) % 1440;
    const inicioEntardec = (p.fimLuz + 1440 - p.transicao) % 1440;
    if (noIntervalo(m, p.inicioLuz, fimAmanhecer) ||
        noIntervalo(m, inicioEntardec, p.fimLuz)) return QUENTE;
    return FRIA;
  }

  // ---------- Controle por temperatura (frango, 1ª a 3ª semana) ----------
  saidaComTemperatura(m: number): number {
    const p = this.programaAtual();
    const t = this.temperatura;
    if (Number.isNaN(t)) { this.aquecendo = false; return NENHUMA; }

    if (t < p.tempMin) this.aquecendo = true;
    else if (t >= p.tempMin + 1.5) this.aquecendo = false;

    if (t > p.tempMax) this.quenteDemais = true;
    else if (t <= p.tempMax - 0.5) this.quenteDemais = false;

    if (this.aquecendo) return AMBAS;
    if (this.quenteDemais) return NENHUMA;
    return this.saidaAutomatica(m);
  }

  private porTemperatura(): boolean {
    return this.fase === FRANGO && this.semanaLote <= 3;
  }

  saidaDoAutomatico(m: number): number {
    if (this.porTemperatura()) return this.saidaComTemperatura(m);
    return this.saidaAutomatica(m); // 4ª semana em diante e poedeiras: só o horário
  }

  aplicarSaida(s: number): void {
    this.saidaAtual = s;
  }

  // ---------- Sensores (simulados) ----------
  private alvoDoCenario(): number {
    const p = this.programaAtual();
    const meio = (p.tempMin + p.tempMax) / 2;
    if (this.cenario === 'abaixo') {
      // Na 1ª a 3ª semana, cada lâmpada acesa aquece o galinheiro simulado
      const calor = this.saidaAtual === AMBAS ? 6 : this.saidaAtual === NENHUMA ? 0 : 2; // °C
      return p.tempMin - 3 + (this.porTemperatura() ? calor : 0);
    }
    if (this.cenario === 'acima') return p.tempMax + 3;
    return meio;
  }

  lerSensores(): void {
    // O ambiente se aproxima devagar do valor do cenário, com pequena variação
    const alvo = this.alvoDoCenario();
    const ruido = (this.aleatorio() - 0.5) * 0.1;
    this.tempAmbiente += (alvo - this.tempAmbiente) * 0.2 + ruido;
    this.umidAmbiente = constrain(this.umidAmbiente + (this.aleatorio() - 0.5) * 0.6, 50, 75);

    const dsConectado = this.cenario !== 'semDs18b20' && this.cenario !== 'semSensores';
    const dhtOk = this.cenario !== 'semSensores';

    const tDs = dsConectado ? Math.round(this.tempAmbiente * 16) / 16 : NaN; // resolução de 0,0625 °C
    this.sensorDsOk = dsConectado;

    const h = dhtOk ? Math.round(this.umidAmbiente) : NaN;
    const tD = dhtOk ? Math.round(this.tempAmbiente) : NaN; // DHT11: 1 °C de resolução
    this.umidade = Number.isNaN(h) ? NaN : h;

    if (this.sensorDsOk) this.temperatura = tDs;               // sensor principal
    else if (!Number.isNaN(tD)) this.temperatura = tD;         // reserva (DHT11, ±2 °C)
    else this.temperatura = NaN;
  }

  verificarAlarme(): void {
    const p = this.programaAtual();
    const t = this.temperatura;
    const fora = Number.isNaN(t) || t < p.tempMin || t > p.tempMax;
    if (!fora) this.silenciado = false; // voltou ao normal: rearma o aviso
    this.alarme = fora;
  }

  // ---------- Relógio ----------
  private dataSimulada(): Date {
    return new Date(this.agora() + this.deslocamentoMs);
  }

  minutosDoDia(): number {
    const d = this.dataSimulada();
    return d.getHours() * 60 + d.getMinutes();
  }

  /** Acerta a hora simulada (mesma regra da rota /hora: segundos zerados). */
  acertarHora(hh: number, mm: number): void {
    const d = this.dataSimulada();
    const alvo = new Date(d.getFullYear(), d.getMonth(), d.getDate(), hh, mm, 0, 0);
    this.deslocamentoMs = alvo.getTime() - this.agora();
  }

  // ---------- Botões ----------
  botaoModo(): void {
    this.modo = (this.modo + 1) % 3;
  }

  botaoSelecao(): void {
    if (this.alarme && !this.silenciado) this.silenciado = true; // primeiro silencia o alarme
    else if (this.modo === MANUAL) this.saidaManual = (this.saidaManual + 1) % 4;
  }

  // ---------- Display LCD 16x2 ----------
  atualizarTela(): void {
    const d = this.dataSimulada();
    const t = this.temperatura;
    const temp = Number.isNaN(t) ? '--.-C' : t.toFixed(1).padStart(4, ' ') + 'C';
    const l1 = `${dois(d.getHours())}:${dois(d.getMinutes())} ${MODO_LCD[this.modo]} ${temp}`;

    this.ciclo = (this.ciclo + 1) % 256;
    let l2: string;
    if (this.alarme && this.ciclo % 2 === 0) {
      l2 = Number.isNaN(t) ? 'ALERTA: SENSOR' : this.silenciado ? 'ALERTA (MUDO)' : 'ALERTA: TEMP';
    } else if (Number.isNaN(this.umidade)) {
      l2 = `UR --% ${SAIDA_LCD[this.saidaAtual]}`;
    } else {
      l2 = `UR ${Math.round(this.umidade).toString().padStart(2, ' ')}% ${SAIDA_LCD[this.saidaAtual]}`;
    }
    this.lcdL1 = l1.slice(0, 16); // snprintf em char[17]
    this.lcdL2 = l2.slice(0, 16);
  }

  // Aplica a saída do modo atual (no loop e logo depois de cada comando)
  atualizarSaida(minutos = this.minutosDoDia()): void {
    if (this.modo === AUTOMATICO) this.aplicarSaida(this.saidaDoAutomatico(minutos));
    else if (this.modo === MANUAL) this.aplicarSaida(this.saidaManual);
    else this.aplicarSaida(NENHUMA);
  }

  // ---------- Corpo do loop() a cada 2 s ----------
  loop(): void {
    const minutos = this.minutosDoDia();
    this.lerSensores();
    this.atualizarSaida(minutos);
    this.verificarAlarme();
    this.atualizarTela();
  }

  // ---------- Rotas do servidor ----------
  rotaModo(m: number): void {
    this.modo = constrain(m, 0, 2);
    this.atualizarSaida();
  }

  rotaSaida(s: number): void {
    this.saidaManual = constrain(s, 0, 3);
    this.atualizarSaida();
  }

  rotaFase(f: number, sem?: number): void {
    this.fase = constrain(f, 0, 1);
    if (sem !== undefined) this.semanaLote = constrain(sem, 1, 6);
    this.atualizarSaida();
  }

  /** GET /limites: valida tudo e só então grava. Devolve false se recusar. */
  rotaLimites(l: Limites): boolean {
    if (validarLimites(l)) return false;
    this.maxFrango = [...l.semanas];
    this.tempPostMax = l.postura;
    return true;
  }

  /** GET /padrao */
  rotaPadrao(): void {
    this.maxFrango = [...MAXIMAS_PADRAO.semanas];
    this.tempPostMax = MAXIMAS_PADRAO.postura;
  }

  limites(): Limites {
    return { semanas: [...this.maxFrango], postura: this.tempPostMax };
  }

  /** Troca o cenário. O ambiente muda aos poucos, como num galinheiro real. */
  definirCenario(c: Cenario): void {
    this.cenario = c;
  }

  // ---------- GET /api/estado ----------
  estado(): Estado {
    const p = this.programaAtual();
    const d = this.dataSimulada();
    const t = this.temperatura;
    let tipo: TipoAlarme = 'NENHUM';
    if (this.alarme) {
      if (Number.isNaN(t)) tipo = 'SENSOR';
      else if (t < p.tempMin) tipo = 'TEMP_BAIXA';
      else tipo = 'TEMP_ALTA';
    }
    const hm = (m: number) => `${dois(Math.floor(m / 60))}:${dois(m % 60)}`;
    return {
      versao: '2.0',
      hora: `${dois(d.getHours())}:${dois(d.getMinutes())}`,
      data: `${dois(d.getDate())}/${dois(d.getMonth() + 1)}/${d.getFullYear()}`,
      horaValida: true,
      modo: MODOS[this.modo] as Modo,
      saidaAtual: SAIDAS[this.saidaAtual] as Saida,
      saidaManual: SAIDAS[this.saidaManual] as Saida,
      fase: FASES[this.fase] as Fase,
      semana: this.semanaLote,
      temperatura: Number.isNaN(t) ? null : Math.round(t * 100) / 100,
      umidade: Number.isNaN(this.umidade) ? null : Math.round(this.umidade),
      fonte: this.sensorDsOk ? 'DS18B20' : Number.isNaN(t) ? 'NENHUMA' : 'DHT11',
      faixa: { min: p.tempMin, max: p.tempMax },
      programa: { inicio: hm(p.inicioLuz), fim: hm(p.fimLuz), transicao: p.transicao },
      alarme: { ativo: this.alarme, tipo, silenciado: this.silenciado },
      friaDemonstracao: true, // como FRIA_SO_DEMONSTRACAO no firmware
      lcd: [this.lcdL1, this.lcdL2],
    };
  }
}
