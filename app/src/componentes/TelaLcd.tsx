// Réplica do LCD 16x2: as duas linhas que o firmware escreveu no display.

import { T } from '../textos';

export function TelaLcd({ linhas }: { linhas: [string, string] | null }) {
  const l = linhas ?? ['', ''];
  return (
    <figure className="av-lcd" aria-label={T.lcd}>
      {l.map((texto, i) => (
        <span key={i} className="av-lcd-linha">
          {texto.padEnd(16, ' ').slice(0, 16)}
        </span>
      ))}
    </figure>
  );
}
