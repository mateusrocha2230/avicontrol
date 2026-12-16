// Tabela nativa e leve. O Table do Astryx traz filtros, paginação e menus
// que somam dezenas de KB; aqui só são mostradas tabelas pequenas e fixas,
// e o build do ESP32 tem limite de 400 KB.

import type { ReactNode } from 'react';

interface Props {
  titulo: string; // nome acessível (caption oculto)
  colunas: string[];
  linhas: ReactNode[][];
  /** Índice da linha destacada (texto em negrito e marca "Atual"). */
  destaque?: number | null;
}

export function TabelaSimples({ titulo, colunas, linhas, destaque }: Props) {
  return (
    <div className="av-tabela-rolagem">
      <table className="av-tabela">
        <caption className="av-oculto">{titulo}</caption>
        <thead>
          <tr>
            {colunas.map((c) => (
              <th key={c} scope="col">{c}</th>
            ))}
          </tr>
        </thead>
        <tbody>
          {linhas.map((linha, i) => (
            <tr key={i} data-destaque={destaque === i ? '' : undefined}>
              {linha.map((celula, j) =>
                j === 0 ? (
                  <th key={j} scope="row">{celula}</th>
                ) : (
                  <td key={j}>{celula}</td>
                ),
              )}
            </tr>
          ))}
        </tbody>
      </table>
    </div>
  );
}
