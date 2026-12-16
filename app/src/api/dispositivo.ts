// Conexão com o ESP32 (painel servido em http://192.168.4.1).
// Lê GET /api/estado e envia os comandos das rotas do firmware com json=1.

import type { Conexao, Estado, Fase, Modo, Saida } from './tipos';
import { FASES, MODOS, SAIDAS, ehEstado } from './tipos';

const LIMITE_MS = 2500;

async function pedir(caminho: string, limiteMs = LIMITE_MS): Promise<unknown> {
  const controle = new AbortController();
  const tempo = setTimeout(() => controle.abort(), limiteMs);
  try {
    const r = await fetch(caminho, { cache: 'no-store', signal: controle.signal });
    const corpo: unknown = await r.json().catch(() => null);
    if (!r.ok) {
      const erro = (corpo as { erro?: string } | null)?.erro;
      throw new Error(erro ?? `HTTP ${r.status}`);
    }
    return corpo;
  } finally {
    clearTimeout(tempo);
  }
}

export async function lerEstadoDoAparelho(): Promise<Estado> {
  const corpo = await pedir('/api/estado');
  if (!ehEstado(corpo)) throw new Error('Resposta inválida');
  return corpo;
}

async function comando(caminho: string): Promise<void> {
  const corpo = (await pedir(caminho)) as { ok?: boolean } | null;
  if (!corpo?.ok) throw new Error('O controlador não confirmou o comando');
}

export function criarConexaoAparelho(): Conexao {
  return {
    tipo: 'aparelho',
    lerEstado: lerEstadoDoAparelho,
    definirModo: (m: Modo) => comando(`/modo?m=${MODOS.indexOf(m)}&json=1`),
    definirSaida: (s: Saida) => comando(`/saida?s=${SAIDAS.indexOf(s)}&json=1`),
    definirFase: (f: Fase, semana: number) =>
      comando(`/fase?f=${FASES.indexOf(f)}&sem=${semana}&json=1`),
    acertarHora: (h: number, min: number) => comando(`/hora?h=${h}&min=${min}&json=1`),
  };
}
