// Temperatura máxima por semana: valores de fábrica, validação e o formato
// das rotas /limites, /padrao e /config do firmware.

import type { Limites } from './api/tipos';

// Mínimas fixas (ABREU, 2019): semanas 1 a 6 do frango e fase postura
export const MINIMAS_FRANGO = [32, 29, 26, 23, 20, 19] as const;
export const MINIMA_POSTURA = 20;

export const MAXIMAS_PADRAO: Limites = { semanas: [35, 32, 29, 26, 23, 21], postura: 28 };

export const TEMP_MIN_ACEITA = 10;
export const TEMP_MAX_ACEITA = 45;
export const PASSO = 0.5;

/** Aceita ponto ou vírgula. Devolve NaN se não for um número. */
export function lerDecimal(texto: string): number {
  const t = texto.trim().replace(',', '.');
  return /^\d+(\.\d+)?$/.test(t) ? Number(t) : NaN;
}

export type ErroLimite = 'invalido' | 'foraDaFaixa' | 'menorQueMinima' | 'passo';

/** Confere uma máxima antes de enviar. Devolve null quando está certa. */
export function validarMaxima(valor: number, minima: number): ErroLimite | null {
  if (Number.isNaN(valor)) return 'invalido';
  if (valor < TEMP_MIN_ACEITA || valor > TEMP_MAX_ACEITA) return 'foraDaFaixa';
  if (valor <= minima) return 'menorQueMinima';
  if (Math.abs(valor / PASSO - Math.round(valor / PASSO)) > 1e-9) return 'passo';
  return null;
}

/** Primeiro erro entre as sete máximas (índice 0 a 5 = semanas, 6 = postura). */
export function validarLimites(l: Limites): { indice: number; erro: ErroLimite } | null {
  const minimas = [...MINIMAS_FRANGO, MINIMA_POSTURA];
  const valores = [...l.semanas, l.postura];
  for (let i = 0; i < valores.length; i++) {
    const erro = validarMaxima(valores[i], minimas[i]);
    if (erro) return { indice: i, erro };
  }
  return null;
}

/** Caminho de GET /limites (sempre com ponto decimal). */
export function caminhoLimites(l: Limites): string {
  const partes = l.semanas.map((v, i) => `m${i + 1}=${v}`);
  partes.push(`mp=${l.postura}`);
  return `/limites?${partes.join('&')}`;
}

/** Extrai os value= dos inputs m1..m6 e mp da página /config. */
export function lerLimitesDoHtml(html: string): Limites | null {
  const pegar = (nome: string): number => {
    for (const tag of html.match(/<input\b[^>]*>/gi) ?? []) {
      if (new RegExp(`\\bname=['"]${nome}['"]`, 'i').test(tag)) {
        const v = /\bvalue=['"]([^'"]*)['"]/i.exec(tag);
        return v ? lerDecimal(v[1]) : NaN;
      }
    }
    return NaN;
  };
  const semanas = [1, 2, 3, 4, 5, 6].map((s) => pegar(`m${s}`));
  const postura = pegar('mp');
  return [...semanas, postura].some(Number.isNaN) ? null : { semanas, postura };
}

/** Lê o resultado do redirecionamento: ok=1 salvou, erro=1 recusou. */
export function resultadoDoLocation(location: string | null | undefined): boolean {
  if (!location) return false;
  return /[?&]ok=1(?:&|$)/.test(location);
}
