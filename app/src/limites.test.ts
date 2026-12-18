import { describe, expect, it } from 'vitest';
import { Simulador } from './demo/simulador';
import {
  MAXIMAS_PADRAO, caminhoLimites, lerDecimal, lerLimitesDoHtml, resultadoDoLocation, validarMaxima,
} from './limites';

describe('validação das máximas', () => {
  it('aceita ponto ou vírgula', () => {
    expect(lerDecimal('28,5')).toBe(28.5);
    expect(lerDecimal('28.5')).toBe(28.5);
    expect(lerDecimal('abc')).toBeNaN();
  });
  it('recusa fora de 10 a 45, menor ou igual à mínima e passo diferente de 0,5', () => {
    expect(validarMaxima(9.5, 5)).toBe('foraDaFaixa');
    expect(validarMaxima(45.5, 20)).toBe('foraDaFaixa');
    expect(validarMaxima(32, 32)).toBe('menorQueMinima');
    expect(validarMaxima(33.3, 32)).toBe('passo');
    expect(validarMaxima(NaN, 32)).toBe('invalido');
    expect(validarMaxima(33.5, 32)).toBeNull();
  });
});

describe('rotas do firmware', () => {
  it('monta /limites com ponto decimal', () => {
    expect(caminhoLimites({ semanas: [35, 32, 29, 26, 23, 21.5], postura: 28 }))
      .toBe('/limites?m1=35&m2=32&m3=29&m4=26&m5=23&m6=21.5&mp=28');
  });
  it('lê os value= da página /config', () => {
    const html = "<input name='m1' value='35.0' size='4'><input name='m2' value='32.0'>"
      + "<input name='m3' value='29.0'><input name='m4' value='26.0'><input name='m5' value='23.0'>"
      + "<input name='m6' value='21.5'><input name='mp' value='28.0'>";
    expect(lerLimitesDoHtml(html)).toEqual({ semanas: [35, 32, 29, 26, 23, 21.5], postura: 28 });
    expect(lerLimitesDoHtml('<html></html>')).toBeNull();
  });
  it('interpreta o Location', () => {
    expect(resultadoDoLocation('/config?ok=1')).toBe(true);
    expect(resultadoDoLocation('/config?erro=1')).toBe(false);
    expect(resultadoDoLocation(null)).toBe(false);
  });
});

describe('simulador', () => {
  it('salva, recusa tudo ou nada e restaura o padrão', () => {
    const sim = new Simulador();
    expect(sim.rotaLimites({ semanas: [36, 33, 30, 27, 24, 22], postura: 29 })).toBe(true);
    expect(sim.limites().semanas[0]).toBe(36);
    expect(sim.rotaLimites({ semanas: [37, 33, 30, 27, 24, 19], postura: 29 })).toBe(false);
    expect(sim.limites().semanas[0]).toBe(36);
    sim.rotaPadrao();
    expect(sim.limites()).toEqual(MAXIMAS_PADRAO);
  });
});
