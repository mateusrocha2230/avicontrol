// Números no padrão brasileiro: vírgula decimal e espaço antes da unidade.

import { T } from './textos';

export function numero(v: number, casas: number): string {
  return v.toLocaleString('pt-BR', {
    minimumFractionDigits: casas,
    maximumFractionDigits: casas,
  });
}

/** Limite de faixa: inteiro sem casas ("26"), fracionário com uma ("20,5"). */
export function limite(v: number): string {
  return Number.isInteger(v) ? String(v) : numero(v, 1);
}

export function grau(v: number | null | undefined): string {
  return v == null ? T.semDado : `${numero(v, 1)} °C`;
}

export function porcento(v: number | null | undefined): string {
  return v == null ? T.semDado : `${numero(v, 0)} %`;
}

export function faixa(min: number, max: number): string {
  return `${limite(min)} a ${limite(max)} °C`;
}

export function semanaOrdinal(n: number): string {
  return `${n}ª semana`;
}

const dois = (n: number) => String(n).padStart(2, '0');

export function horaMinuto(d: Date): string {
  return `${dois(d.getHours())}:${dois(d.getMinutes())}`;
}

export function horaMinutoSegundo(d: Date): string {
  return `${horaMinuto(d)}:${dois(d.getSeconds())}`;
}
