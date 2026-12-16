// Régua simples com a faixa de conforto e a posição da temperatura.
// Cores lisas: neutro dentro da faixa, cor de alarme fora dela.

import { faixa as textoFaixa, grau, limite } from '../formato';
import { posicaoNaFaixa } from '../faixa';
import { T } from '../textos';

interface Props {
  temperatura: number | null;
  min: number;
  max: number;
}

export function IndicadorFaixa({ temperatura, min, max }: Props) {
  const margem = Math.max(2, (max - min) * 0.6);
  const de = min - margem;
  const ate = max + margem;
  const pct = (v: number) => `${((Math.min(ate, Math.max(de, v)) - de) / (ate - de)) * 100}%`;
  const posicao = temperatura == null ? null : posicaoNaFaixa(temperatura, min, max);

  const descricao =
    temperatura == null
      ? `${T.faixaConforto}: ${textoFaixa(min, max)}`
      : `${grau(temperatura)}, ${T.posicaoNaFaixa[posicao!].toLowerCase()} de ${textoFaixa(min, max)}`;

  return (
    <div className="av-faixa" role="img" aria-label={descricao}>
      <div className="av-faixa-trilho">
        <div className="av-faixa-conforto" style={{ left: pct(min), right: `calc(100% - ${pct(max)})` }} />
        {temperatura != null && (
          <div className="av-faixa-marcador" data-posicao={posicao} style={{ left: pct(temperatura) }} />
        )}
      </div>
      <div className="av-faixa-limites" aria-hidden="true">
        <span style={{ left: pct(min) }}>{limite(min)}</span>
        <span style={{ left: pct(max) }}>{limite(max)}</span>
      </div>
    </div>
  );
}
