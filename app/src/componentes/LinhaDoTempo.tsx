// Linha do tempo de 24 h do programa de luz: apagada, luz quente e luz fria,
// com um marcador na hora do aparelho.

import type { Estado } from '../api/tipos';
import { hhmm, minutos, trechosDoDia, type Trecho } from '../programaLuz';
import { T } from '../textos';

const NOME: Record<Trecho, string> = {
  escuro: T.legenda.escuro,
  quente: T.legenda.quente,
  fria: T.legenda.fria,
};

interface Props {
  programa: Estado['programa'];
  hora: string | null; // "HH:MM" do aparelho
}

export function LinhaDoTempo({ programa, hora }: Props) {
  const trechos = trechosDoDia(programa);
  const agora = hora ? minutos(hora) : null;
  const pct = (m: number) => `${(m / 1440) * 100}%`;
  const descricao = trechos
    .map((t) => `${hhmm(t.de)} a ${hhmm(t.ate)}: ${NOME[t.tipo].toLowerCase()}`)
    .join('; ');

  return (
    <div className="av-linha">
      <div className="av-linha-barra" role="img" aria-label={descricao}>
        {trechos.map((t) => (
          <div
            key={t.de}
            className="av-linha-trecho"
            data-tipo={t.tipo}
            style={{ left: pct(t.de), width: pct(t.ate - t.de) }}
          />
        ))}
        {agora != null && (
          <div className="av-linha-agora" style={{ left: pct(agora) }} title={`${T.legenda.agora}: ${hora}`} />
        )}
      </div>
      <div className="av-linha-escala" aria-hidden="true">
        {[0, 6, 12, 18, 24].map((h) => (
          <span key={h} style={{ left: pct(h * 60) }}>
            {String(h).padStart(2, '0')}h
          </span>
        ))}
      </div>
      <ul className="av-legenda">
        {(['escuro', 'quente', 'fria'] as Trecho[]).map((t) => (
          <li key={t}>
            <span className="av-amostra" data-tipo={t} aria-hidden="true" />
            {NOME[t]}
          </li>
        ))}
        {agora != null && (
          <li>
            <span className="av-amostra" data-tipo="agora" aria-hidden="true" />
            {T.legenda.agora} ({hora})
          </li>
        )}
      </ul>
    </div>
  );
}
