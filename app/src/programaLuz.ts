// Leitura do campo "programa" que o controlador envia em /api/estado.
// Só para desenhar a linha do tempo e mostrar a próxima troca: quem decide
// as luzes é o firmware. A regra é a mesma de saidaAutomatica() no .ino.

import type { Estado } from './api/tipos';

/** Frango até a 3ª semana: a temperatura também comanda as lâmpadas (igual ao firmware). */
export function porTemperatura(e: { fase: string; semana: number }): boolean {
  return e.fase === 'FRANGO' && e.semana <= 3;
}

export type Trecho = 'escuro' | 'quente' | 'fria';

export const minutos = (hhmm: string): number => {
  const [h, m] = hhmm.split(':').map(Number);
  return h * 60 + m;
};

export const hhmm = (m: number): string => {
  const x = ((m % 1440) + 1440) % 1440;
  return `${String(Math.floor(x / 60)).padStart(2, '0')}:${String(x % 60).padStart(2, '0')}`;
};

/** Os quatro instantes de troca do programa, em minutos do dia. */
export function trocas(p: Estado['programa']): { minuto: number; para: Trecho }[] {
  const ini = minutos(p.inicio);
  const fim = minutos(p.fim);
  return [
    { minuto: ini, para: 'quente' },
    { minuto: (ini + p.transicao) % 1440, para: 'fria' },
    { minuto: (fim + 1440 - p.transicao) % 1440, para: 'quente' },
    { minuto: fim, para: 'escuro' },
  ];
}

/** Próxima troca a partir do minuto atual (estritamente depois dele). */
export function proximaTroca(p: Estado['programa'], agora: number) {
  let melhor = trocas(p)[0];
  let menor = Infinity;
  for (const t of trocas(p)) {
    const falta = (t.minuto - agora + 1440) % 1440 || 1440;
    if (falta < menor) {
      menor = falta;
      melhor = t;
    }
  }
  return melhor;
}

/** Trechos do dia (00:00 a 24:00) para a linha do tempo, em minutos. */
export function trechosDoDia(p: Estado['programa']): { de: number; ate: number; tipo: Trecho }[] {
  const marcos = trocas(p);
  // Começa em 00:00 com o trecho em vigor naquele minuto
  const pontos = [...marcos].sort((a, b) => a.minuto - b.minuto);
  const ultimo = pontos[pontos.length - 1];
  const resultado: { de: number; ate: number; tipo: Trecho }[] = [];
  let de = 0;
  let tipo = ultimo.para;
  for (const t of pontos) {
    if (t.minuto > de) resultado.push({ de, ate: t.minuto, tipo });
    de = t.minuto;
    tipo = t.para;
  }
  if (de < 1440) resultado.push({ de, ate: 1440, tipo });
  return resultado;
}

/** Duração do período de luz, em horas ("18 h"). */
export function horasDeLuz(p: Estado['programa']): string {
  const d = (minutos(p.fim) - minutos(p.inicio) + 1440) % 1440;
  return d % 60 === 0 ? `${d / 60} h` : `${Math.floor(d / 60)} h ${d % 60} min`;
}
