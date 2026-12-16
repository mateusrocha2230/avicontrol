// Conexão do app Windows com o ESP32. O pedido HTTP é feito pelo processo
// principal do Electron (sem CORS); o firmware não precisa mudar.

import type { Conexao, Fase, Modo, Saida } from '../api/tipos';
import { FASES, MODOS, SAIDAS, ehEstado } from '../api/tipos';

export interface Ponte {
  endereco: string;
  pedir(caminho: string): Promise<{ status: number; corpo: unknown }>;
  conectarRede(): Promise<{ ok: boolean; mensagem: string }>;
  abrirRedes(): Promise<void>;
}

declare global {
  interface Window {
    galinheiro?: Ponte;
  }
}

export function criarConexaoWindows(ponte: Ponte): Conexao {
  const comando = async (caminho: string) => {
    const r = await ponte.pedir(caminho);
    if (r.status !== 200 || !(r.corpo as { ok?: boolean } | null)?.ok) {
      throw new Error('O controlador não confirmou o comando');
    }
  };
  return {
    tipo: 'aparelho',
    endereco: ponte.endereco,
    lerEstado: async () => {
      const r = await ponte.pedir('/api/estado');
      if (r.status !== 200 || !ehEstado(r.corpo)) throw new Error('Resposta inválida');
      return r.corpo;
    },
    definirModo: (m: Modo) => comando(`/modo?m=${MODOS.indexOf(m)}&json=1`),
    definirSaida: (s: Saida) => comando(`/saida?s=${SAIDAS.indexOf(s)}&json=1`),
    definirFase: (f: Fase, semana: number) =>
      comando(`/fase?f=${FASES.indexOf(f)}&sem=${semana}&json=1`),
    acertarHora: (h: number, min: number) => comando(`/hora?h=${h}&min=${min}&json=1`),
  };
}
