import { useEffect, useState } from 'react';

export const TELAS = ['visao', 'iluminacao', 'lote', 'limites', 'aparelho'] as const;
export type Tela = (typeof TELAS)[number];

function lerHash(): Tela {
  const nome = location.hash.replace(/^#\/?/, '');
  return (TELAS as readonly string[]).includes(nome) ? (nome as Tela) : 'visao';
}

/** Tela atual pelo endereço (#/iluminacao), para o botão voltar funcionar. */
export function useTela(): [Tela, (t: Tela) => void] {
  const [tela, setTela] = useState<Tela>(lerHash);
  useEffect(() => {
    const mudar = () => setTela(lerHash());
    window.addEventListener('hashchange', mudar);
    return () => window.removeEventListener('hashchange', mudar);
  }, []);
  const ir = (t: Tela) => {
    if (lerHash() !== t) location.hash = `#/${t}`;
    setTela(t);
  };
  return [tela, ir];
}
