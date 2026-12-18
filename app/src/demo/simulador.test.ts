import { describe, expect, it } from 'vitest';
import {
  AMBAS, AUTOMATICO, FRANGO, FRIA, MANUAL, MONITORAMENTO, NENHUMA, POSTURA, QUENTE,
  Simulador, noIntervalo,
} from './simulador';

// Relógio fixo: 15/12/2026 12:00 (hora local)
const BASE = new Date(2026, 11, 15, 12, 0, 0).getTime();
const novo = () => new Simulador({ agora: () => BASE, aleatorio: () => 0.5 });
const m = (hhmm: string) => {
  const [h, mi] = hhmm.split(':').map(Number);
  return h * 60 + mi;
};

/** Leva a temperatura simulada até perto do alvo do cenário. */
function estabilizar(s: Simulador) {
  for (let i = 0; i < 60; i++) s.loop();
}

describe('noIntervalo', () => {
  it('intervalo no mesmo dia: inclui o início e exclui o fim', () => {
    expect(noIntervalo(m('04:00'), m('04:00'), m('22:00'))).toBe(true);
    expect(noIntervalo(m('21:59'), m('04:00'), m('22:00'))).toBe(true);
    expect(noIntervalo(m('22:00'), m('04:00'), m('22:00'))).toBe(false);
    expect(noIntervalo(m('03:59'), m('04:00'), m('22:00'))).toBe(false);
  });

  it('intervalo que passa da meia-noite', () => {
    expect(noIntervalo(m('23:30'), m('23:00'), m('01:00'))).toBe(true);
    expect(noIntervalo(m('00:30'), m('23:00'), m('01:00'))).toBe(true);
    expect(noIntervalo(m('01:00'), m('23:00'), m('01:00'))).toBe(false);
    expect(noIntervalo(m('22:59'), m('23:00'), m('01:00'))).toBe(false);
  });
});

describe('programa de luz: frango, 1ª semana (00:30 às 23:30)', () => {
  const s = novo();
  s.fase = FRANGO;
  s.semanaLote = 1;

  it.each([
    ['00:00', NENHUMA],
    ['00:29', NENHUMA],
    ['00:30', QUENTE],
    ['00:59', QUENTE],
    ['01:00', FRIA],
    ['12:00', FRIA],
    ['22:59', FRIA],
    ['23:00', QUENTE],
    ['23:29', QUENTE],
    ['23:30', NENHUMA],
    ['23:59', NENHUMA],
  ])('%s', (hora, saida) => {
    expect(s.saidaAutomatica(m(hora))).toBe(saida);
  });

  it('faixa de alarme 32 a 35 °C', () => {
    const p = s.programaAtual();
    expect([p.tempMin, p.tempMax]).toEqual([32, 35]);
  });
});

describe('programa de luz: frango, 2ª a 6ª semana (04:00 às 22:00)', () => {
  const s = novo();
  s.fase = FRANGO;
  s.semanaLote = 3;

  it.each([
    ['03:59', NENHUMA],
    ['04:00', QUENTE],
    ['04:29', QUENTE],
    ['04:30', FRIA],
    ['21:29', FRIA],
    ['21:30', QUENTE],
    ['21:59', QUENTE],
    ['22:00', NENHUMA],
  ])('%s', (hora, saida) => {
    expect(s.saidaAutomatica(m(hora))).toBe(saida);
  });

  it.each([
    [2, 29, 32], [3, 26, 29], [4, 23, 26], [5, 20, 23], [6, 19, 21],
  ])('semana %i: faixa %i a %i °C (Tabela 1)', (sem, min, max) => {
    s.semanaLote = sem;
    const p = s.programaAtual();
    expect([p.inicioLuz, p.fimLuz, p.tempMin, p.tempMax]).toEqual([m('04:00'), m('22:00'), min, max]);
  });
});

describe('programa de luz: poedeira em produção (04:00 às 20:00)', () => {
  const s = novo();
  s.fase = POSTURA;

  it.each([
    ['03:59', NENHUMA],
    ['04:00', QUENTE],
    ['04:30', FRIA],
    ['19:29', FRIA],
    ['19:30', QUENTE],
    ['19:59', QUENTE],
    ['20:00', NENHUMA],
  ])('%s', (hora, saida) => {
    expect(s.saidaAutomatica(m(hora))).toBe(saida);
  });

  it('faixa de 20 a 28 °C definida no código', () => {
    const p = s.programaAtual();
    expect([p.tempMin, p.tempMax]).toEqual([20, 28]);
  });
});

describe('modos', () => {
  it('Automático segue o programa pela hora do relógio', () => {
    const s = novo();
    s.acertarHora(0, 45); // 1ª semana: luz quente
    s.loop();
    expect(s.saidaAtual).toBe(QUENTE);
    s.acertarHora(12, 0);
    s.loop();
    expect(s.saidaAtual).toBe(FRIA);
  });

  it('Manual aplica a saída escolhida; Monitoramento apaga tudo', () => {
    const s = novo();
    s.rotaModo(MANUAL);
    s.rotaSaida(AMBAS);
    s.loop();
    expect(s.estado().saidaAtual).toBe('QUENTE+FRIA');
    s.rotaModo(MONITORAMENTO);
    s.loop();
    expect(s.estado().saidaAtual).toBe('DESLIGADA');
  });

  it('a rota /saida só grava a escolha, sem trocar o modo', () => {
    const s = novo();
    s.rotaSaida(QUENTE);
    s.loop();
    expect(s.modo).toBe(AUTOMATICO);
    expect(s.estado().saidaManual).toBe('QUENTE');
  });

  it('botão MODO alterna Automático → Manual → Monitoramento → Automático', () => {
    const s = novo();
    s.botaoModo();
    expect(s.modo).toBe(MANUAL);
    s.botaoModo();
    expect(s.modo).toBe(MONITORAMENTO);
    s.botaoModo();
    expect(s.modo).toBe(AUTOMATICO);
  });

  it('botão SELEÇÃO troca a saída manual em sequência quando não há alarme', () => {
    const s = novo();
    s.rotaModo(MANUAL);
    s.loop();
    expect(s.alarme).toBe(false);
    s.botaoSelecao();
    expect(s.saidaManual).toBe(QUENTE);
    s.botaoSelecao();
    s.botaoSelecao();
    s.botaoSelecao();
    expect(s.saidaManual).toBe(NENHUMA);
  });

  it('a temperatura não depende das luzes', () => {
    const a = novo();
    const b = novo();
    a.rotaModo(MANUAL);
    a.rotaSaida(AMBAS);
    b.rotaModo(MONITORAMENTO);
    estabilizar(a);
    estabilizar(b);
    expect(a.temperatura).toBe(b.temperatura);
  });
});

describe('alarme', () => {
  it('sem alarme dentro da faixa', () => {
    const s = novo();
    estabilizar(s);
    expect(s.estado().alarme).toEqual({ ativo: false, tipo: 'NENHUM', silenciado: false });
  });

  it('temperatura baixa e alta', () => {
    const s = novo();
    s.semanaLote = 4; // sem aquecimento automático
    s.definirCenario('abaixo');
    estabilizar(s);
    expect(s.estado().alarme.tipo).toBe('TEMP_BAIXA');
    s.definirCenario('acima');
    estabilizar(s);
    expect(s.estado().alarme.tipo).toBe('TEMP_ALTA');
  });

  it('SELEÇÃO silencia; o aviso continua; ao voltar à faixa, rearma sozinho', () => {
    const s = novo();
    s.rotaModo(MANUAL);
    s.definirCenario('acima');
    estabilizar(s);
    expect(s.alarme).toBe(true);

    s.botaoSelecao(); // primeiro aperto só silencia, não troca a saída
    expect(s.silenciado).toBe(true);
    expect(s.saidaManual).toBe(NENHUMA);
    s.loop();
    expect(s.estado().alarme).toEqual({ ativo: true, tipo: 'TEMP_ALTA', silenciado: true });

    s.definirCenario('normal');
    estabilizar(s);
    expect(s.estado().alarme).toEqual({ ativo: false, tipo: 'NENHUM', silenciado: false });

    s.definirCenario('acima');
    estabilizar(s);
    expect(s.estado().alarme).toEqual({ ativo: true, tipo: 'TEMP_ALTA', silenciado: false });
  });

  it('sem o DS18B20, usa o DHT11', () => {
    const s = novo();
    s.definirCenario('semDs18b20');
    s.loop();
    const e = s.estado();
    expect(e.fonte).toBe('DHT11');
    expect(e.temperatura).not.toBeNull();
    expect(Number.isInteger(e.temperatura)).toBe(true);
  });

  it('falha nos dois sensores: alarme de sensor e null no JSON', () => {
    const s = novo();
    s.definirCenario('semSensores');
    s.loop();
    const e = s.estado();
    expect(e.fonte).toBe('NENHUMA');
    expect(e.temperatura).toBeNull();
    expect(e.umidade).toBeNull();
    expect(e.alarme).toEqual({ ativo: true, tipo: 'SENSOR', silenciado: false });
    expect(JSON.parse(JSON.stringify(e)).temperatura).toBeNull();
  });
});

describe('LCD 16x2', () => {
  it('linha 1 com hora, modo e temperatura; linha 2 com umidade e saída', () => {
    const s = novo();
    s.acertarHora(14, 32);
    s.rotaModo(MANUAL);
    s.rotaSaida(FRIA);
    estabilizar(s);
    const [l1, l2] = s.estado().lcd;
    expect(l1).toMatch(/^14:32 MAN {2}\d\d\.\dC$/);
    expect(l1.length).toBeLessThanOrEqual(16);
    expect(l2).toMatch(/^UR \d\d% FRIA$/);
  });

  it('com alarme, a linha 2 alterna com o aviso', () => {
    const s = novo();
    s.definirCenario('semSensores');
    const linhas = new Set<string>();
    for (let i = 0; i < 4; i++) {
      s.loop();
      linhas.add(s.estado().lcd[1]);
    }
    expect([...linhas]).toContain('ALERTA: SENSOR');
    expect([...linhas].some((l) => l.startsWith('UR --%'))).toBe(true);
  });
});

describe('estado', () => {
  it('programa e faixa vêm de programaAtual', () => {
    const s = novo();
    s.rotaFase(FRANGO, 1);
    expect(s.estado().programa).toEqual({ inicio: '00:30', fim: '23:30', transicao: 30 });
    s.rotaFase(POSTURA);
    const e = s.estado();
    expect(e.programa).toEqual({ inicio: '04:00', fim: '20:00', transicao: 30 });
    expect(e.faixa).toEqual({ min: 20, max: 28 });
    expect(e.fase).toBe('POSTURA');
  });

  it('acertar a hora muda a hora do aparelho simulado', () => {
    const s = novo();
    s.acertarHora(6, 5);
    expect(s.estado().hora).toBe('06:05');
  });
});

describe('controle por temperatura: frango, 1ª a 3ª semana', () => {
  const saida = (t: number, hora = '12:00', s = novo()) => {
    s.temperatura = t;
    return s.saidaDoAutomatico(m(hora));
  };

  it('abaixo do mínimo acende as duas, mesmo no período escuro', () => {
    expect(saida(31)).toBe(AMBAS);
    expect(saida(31, '00:00')).toBe(AMBAS);
  });

  it('continua aquecendo até 1,5 °C acima do mínimo', () => {
    const s = novo();
    expect(saida(31.9, '12:00', s)).toBe(AMBAS);
    expect(saida(33.4, '12:00', s)).toBe(AMBAS);
    expect(saida(33.5, '12:00', s)).toBe(FRIA);
    expect(saida(32.5, '12:00', s)).toBe(FRIA);
  });

  it('na faixa segue o programa de luz', () => {
    expect(saida(33.5, '00:45')).toBe(QUENTE);
    expect(saida(33.5, '00:00')).toBe(NENHUMA);
  });

  it('acima do máximo apaga e só religa 0,5 °C abaixo dele', () => {
    const s = novo();
    expect(saida(35.1, '12:00', s)).toBe(NENHUMA);
    expect(saida(34.8, '12:00', s)).toBe(NENHUMA);
    expect(saida(34.5, '12:00', s)).toBe(FRIA);
  });

  it('sem leitura de temperatura fica apagado', () => {
    expect(saida(NaN)).toBe(NENHUMA);
  });

  it('da 4ª semana em diante e nas poedeiras vale só o horário', () => {
    const s = novo();
    s.semanaLote = 4;
    expect(saida(10, '12:00', s)).toBe(FRIA);
    s.fase = POSTURA;
    s.semanaLote = 1;
    expect(saida(10, '12:00', s)).toBe(FRIA);
  });

  it('na demonstração, o cenário frio aquece até sair do frio', () => {
    const s = novo();
    s.definirCenario('abaixo');
    let maxima = 0;
    for (let i = 0; i < 80; i++) {
      s.loop();
      maxima = Math.max(maxima, s.temperatura);
    }
    expect(maxima).toBeGreaterThanOrEqual(33.5);
    expect(s.temperatura).toBeGreaterThan(30);
  });
});

describe('saída aplicada logo depois do comando', () => {
  it('troca a saída na hora, sem esperar o próximo loop()', () => {
    const sim = novo();
    sim.rotaModo(MANUAL);
    sim.rotaSaida(QUENTE);
    expect(sim.estado().saidaAtual).toBe('QUENTE');
    sim.rotaSaida(FRIA);
    expect(sim.estado().saidaAtual).toBe('FRIA');
    sim.rotaModo(MONITORAMENTO);
    expect(sim.estado().saidaAtual).toBe('DESLIGADA');
  });

  it('informa que a lâmpada fria é só demonstração', () => {
    expect(novo().estado().friaDemonstracao).toBe(true);
  });
});
