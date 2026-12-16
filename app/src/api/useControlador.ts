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

async function escolherConexao(): Promise<{ conexao: Conexao; primeiro?: Estado }> {
  if (!DEMO_FORCADA) {
    try {
      const primeiro = await lerEstadoDoAparelho(); // até 2,5 s
      return { conexao: criarConexaoAparelho(), primeiro };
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

export function useControlador(): Controlador {
  const [conexao, setConexao] = useState<Conexao | null>(null);
  const [estado, setEstado] = useState<Estado | null>(null);
  const [atualizadoEm, setAtualizadoEm] = useState<Date | null>(null);
  const [falhas, setFalhas] = useState(0);
  const [ocupado, setOcupado] = useState(false);
  const [erro, setErro] = useState<string | null>(null);
  const conexaoRef = useRef<Conexao | null>(null);

  // Escolhe a conexão uma vez
  useEffect(() => {
    let vivo = true;
    escolherConexao().then(({ conexao: c, primeiro }) => {
      if (!vivo) {
        if (c.tipo === 'demonstracao') (c as ConexaoDemonstracao).parar();
        return;
      }
      conexaoRef.current = c;
      setConexao(c);
      if (primeiro) {
        setEstado(primeiro);
        setAtualizadoEm(new Date());
      }
    });
    return () => {
      vivo = false;
      const c = conexaoRef.current;
      if (c?.tipo === 'demonstracao') (c as ConexaoDemonstracao).parar();
    };
  }, []);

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

    const ciclo = async () => {
      if (parado || document.hidden) return;
      await atualizar();
      if (!parado && !document.hidden) timer = setTimeout(ciclo, INTERVALO_MS);
    };
    const visibilidade = () => {
      clearTimeout(timer);
      if (!document.hidden) ciclo();
    };

    ciclo();
    document.addEventListener('visibilitychange', visibilidade);
    return () => {
      parado = true;
      clearTimeout(timer);
      document.removeEventListener('visibilitychange', visibilidade);
    };
  }, [conexao, atualizar]);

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
