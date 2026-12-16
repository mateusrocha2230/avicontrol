export type Posicao = 'dentro' | 'abaixo' | 'acima';

/** Onde a temperatura está em relação à faixa de conforto da fase. */
export function posicaoNaFaixa(t: number, min: number, max: number): Posicao {
  if (t < min) return 'abaixo';
  if (t > max) return 'acima';
  return 'dentro';
}
