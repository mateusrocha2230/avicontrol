// Escolhe a conexão (aparelho ou demonstração), lê o estado a cada 2 s
// e envia comandos. O estado mostrado é sempre o que veio do controlador.

import { useCallback, useEffect, useRef, useState } from 'react';
import { criarConexaoDemonstracao, type ConexaoDemonstracao } from './demonstracao';
import { criarConexaoAparelho, lerEstadoDoAparelho } from './dispositivo';
import type { Conexao, Estado } from './tipos';

const INTERVALO_MS = 2000;
const FALHAS_ATE_AVISO = 2;

// build:pages força a demonstração (GitHub Pages não alcança o ESP32)
const DEMO_FORCADA = import.meta.env.VITE_DEMO === '1';

async function escolherConexao(): Promise<{ conexao: Conexao }> {
  if (!DEMO_FORCADA) {
    try {
      await lerEstadoDoAparelho(); // até 2,5 s
      return { conexao: criarConexaoAparelho() };
    } catch {
      // sem aparelho: segue para a demonstração
    }
  }
  return { conexao: criarConexaoDemonstracao() };
}

export interface Controlador {
  conexao: Conexao | null;
  demo: ConexaoDemonstracao | null;
  estado: Estado | null;
  atualizadoEm: Date | null;
  semContato: boolean;
  ocupado: boolean;
  erro: string | null;
  /** Envia um comando, espera a resposta e lê o estado de novo. */
  executar: (comando: (c: Conexao) => Promise<void>) => Promise<boolean>;
  /** Lê o estado agora (usado pelos controles da demonstração). */
  atualizar: () => Promise<void>;
}

/** Painel web: escolhe a conexão sozinho (aparelho ou demonstração). */
export function useControlador(): Controlador {
  const [conexao, setConexao] = useState<Conexao | null>(null);

  useEffect(() => {
    let vivo = true;
    let criada: Conexao | null = null;
    escolherConexao().then(({ conexao: c }) => {
      criada = c;
      if (vivo) setConexao(c);
      else if (c.tipo === 'demonstracao') (c as ConexaoDemonstracao).parar();
    });
    return () => {
      vivo = false;
      if (criada?.tipo === 'demonstracao') (criada as ConexaoDemonstracao).parar();
    };
  }, []);

  return useLeitura(conexao);
}

/** Leitura periódica e comandos sobre uma conexão já escolhida. */
export function useLeitura(conexao: Conexao | null, pausarOculto = true): Controlador {
  const [estado, setEstado] = useState<Estado | null>(null);
  const [atualizadoEm, setAtualizadoEm] = useState<Date | null>(null);
  const [falhas, setFalhas] = useState(0);
  const [ocupado, setOcupado] = useState(false);
  const [erro, setErro] = useState<string | null>(null);
  const conexaoRef = useRef<Conexao | null>(null);
  useEffect(() => {
    conexaoRef.current = conexao;
  }, [conexao]);

  const atualizar = useCallback(async () => {
    const c = conexaoRef.current;
    if (!c) return;
    try {
      const e = await c.lerEstado();
      setEstado(e);
      setAtualizadoEm(new Date());
      setFalhas(0);
    } catch {
      setFalhas((n) => n + 1);
    }
  }, []);

  // Leitura a cada 2 s, pausada com a aba oculta
  useEffect(() => {
    if (!conexao) return;
    let timer: ReturnType<typeof setTimeout> | undefined;
    let parado = false;

    const oculto = () => pausarOculto && document.hidden;
    const ciclo = async () => {
      if (parado || oculto()) return;
      await atualizar();
      if (!parado && !oculto()) timer = setTimeout(ciclo, INTERVALO_MS);
    };
    const visibilidade = () => {
      clearTimeout(timer);
      if (!oculto()) ciclo();
    };

    ciclo();
    document.addEventListener('visibilitychange', visibilidade);
    return () => {
      parado = true;
      clearTimeout(timer);
      document.removeEventListener('visibilitychange', visibilidade);
    };
  }, [conexao, atualizar, pausarOculto]);

  const executar = useCallback(
    async (comando: (c: Conexao) => Promise<void>) => {
      const c = conexaoRef.current;
      if (!c) return false;
      setOcupado(true);
      setErro(null);
      try {
        await comando(c);
        await atualizar();
        return true;
      } catch {
        setErro('comando');
        return false;
      } finally {
        setOcupado(false);
      }
    },
    [atualizar],
  );

  return {
    conexao,
    demo: conexao?.tipo === 'demonstracao' ? (conexao as ConexaoDemonstracao) : null,
    estado,
    atualizadoEm,
    semContato: falhas >= FALHAS_ATE_AVISO,
    ocupado,
    erro,
    executar,
    atualizar,
  };
}
