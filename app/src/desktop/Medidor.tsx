// Medidor em arco da temperatura: trilho neutro, faixa de conforto da fase e
// ponteiro. O ponteiro fica na cor de alarme fora da faixa.

import { faixa as textoFaixa, grau, limite, numero } from '../formato';
import { posicaoNaFaixa } from '../faixa';
import { T } from '../textos';

const INICIO = -120; // graus, a partir do topo
const FIM = 120;
const R = 100;

const ponto = (ang: number, r = R) => {
  const a = ((ang - 90) * Math.PI) / 180;
  return [120 + r * Math.cos(a), 120 + r * Math.sin(a)] as const;
};

function arco(de: number, ate: number) {
  const [x1, y1] = ponto(de);
  const [x2, y2] = ponto(ate);
  return `M ${x1} ${y1} A ${R} ${R} 0 ${ate - de > 180 ? 1 : 0} 1 ${x2} ${y2}`;
}

export function Medidor({ temperatura, min, max }: { temperatura: number | null; min: number; max: number }) {
  const margem = Math.max(4, max - min);
  const de = min - margem;
  const ate = max + margem;
  const ang = (v: number) => INICIO + ((Math.min(ate, Math.max(de, v)) - de) / (ate - de)) * (FIM - INICIO);
  const posicao = temperatura == null ? null : posicaoNaFaixa(temperatura, min, max);
  const descricao = `${grau(temperatura)}, ${T.faixaConforto.toLowerCase()} ${textoFaixa(min, max)}`;

  return (
    <div className="dk-medidor" role="img" aria-label={descricao}>
      <svg viewBox="0 0 240 185" aria-hidden="true">
        <path className="dk-arco" d={arco(INICIO, FIM)} />
        <path className="dk-arco dk-arco-conforto" d={arco(ang(min), ang(max))} />
        {[min, max].map((v) => {
          const [x, y] = ponto(ang(v), R + 17);
          return (
            <text key={v} className="dk-marca" x={x} y={y} textAnchor="middle">
              {limite(v)}
            </text>
          );
        })}
        {temperatura != null && (
          <line
            className="dk-ponteiro"
            data-posicao={posicao}
            x1="120" y1={120 - R + 14} x2="120" y2={120 - R - 12}
            style={{ transform: `rotate(${ang(temperatura)}deg)` }}
          />
        )}
      </svg>
      <div className="dk-medidor-valor" data-posicao={posicao ?? undefined}>
        <span className="dk-numero">{temperatura == null ? T.semDado : numero(temperatura, 1)}</span>
        <span className="dk-unidade">°C</span>
        <span className="dk-situacao">{posicao ? T.posicaoNaFaixa[posicao] : T.semDado}</span>
      </div>
    </div>
  );
}
