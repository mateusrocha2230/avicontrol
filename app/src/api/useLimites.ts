// Máximas salvas no controlador (GET /config). Lê de novo quando a máxima da
// faixa em uso muda no estado, para a tabela do Lote acompanhar a tela Limites.

import { useEffect, useState } from 'react';
import type { Conexao, Limites } from './tipos';

export function useLimites(conexao: Conexao | null, maximaEmUso: number | undefined): Limites | null {
  const [limites, setLimites] = useState<Limites | null>(null);
  useEffect(() => {
    if (!conexao) return;
    let vivo = true;
    conexao
      .lerLimites()
      .then((l) => vivo && setLimites(l))
      .catch(() => {}); // sem leitura: a tabela usa os valores de fábrica
    return () => {
      vivo = false;
    };
  }, [conexao, maximaEmUso]);
  return limites;
}
