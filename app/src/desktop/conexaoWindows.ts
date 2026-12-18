// Conexão do app Windows com o ESP32. O pedido HTTP é feito pelo processo
// principal do Electron (sem CORS); o firmware não precisa mudar.

import type { Conexao, Fase, Limites, Modo, Saida } from '../api/tipos';
import { caminhoLimites, lerLimitesDoHtml, resultadoDoLocation } from '../limites';
import { FASES, MODOS, SAIDAS, caminhoHora, ehEstado } from '../api/tipos';

export interface Ponte {
  endereco: string;
  pedir(caminho: string): Promise<{ status: number; corpo: unknown }>;
  /** Sem seguir redirecionamento: devolve o header Location e o corpo como texto. */
  pedirBruto(caminho: string): Promise<{ status: number; location: string | null; texto: string }>;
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
  // 303 para /config?ok=1 (salvou) ou /config?erro=1 (recusou)
  const redirecionado = async (caminho: string) => {
    const r = await ponte.pedirBruto(caminho);
    if (r.status !== 303 || !resultadoDoLocation(r.location)) {
      throw new Error('O controlador recusou os valores');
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
    acertarHora: (h: number, min: number, data?: Date) => comando(caminhoHora(h, min, data)),
    silenciar: () => comando('/silenciar?json=1'),
    lerLimites: async () => {
      const r = await ponte.pedirBruto('/config');
      const l = r.status === 200 ? lerLimitesDoHtml(r.texto) : null;
      if (!l) throw new Error('Resposta inválida');
      return l;
    },
    salvarLimites: (l: Limites) => redirecionado(caminhoLimites(l)),
    restaurarPadrao: () => redirecionado('/padrao'),
  };
}
