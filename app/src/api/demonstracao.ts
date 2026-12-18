// Demonstração: mesma interface da conexão com o aparelho, com dados do
// simulador (porta da lógica do firmware). O simulador roda um ciclo do
// loop() a cada 2 s, como o ESP32.

import { Simulador } from '../demo/simulador';
import type { Conexao, Fase, Limites, Modo, Saida } from './tipos';
import { FASES, MODOS, SAIDAS } from './tipos';

export interface ConexaoDemonstracao extends Conexao {
  tipo: 'demonstracao';
  simulador: Simulador;
  parar(): void;
}

const atraso = () => new Promise<void>((r) => setTimeout(r, 120));

export function criarConexaoDemonstracao(): ConexaoDemonstracao {
  const simulador = new Simulador();
  const ciclo = setInterval(() => simulador.loop(), 2000);

  return {
    tipo: 'demonstracao',
    simulador,
    parar: () => clearInterval(ciclo),
    lerEstado: async () => {
      await atraso();
      return simulador.estado();
    },
    definirModo: async (m: Modo) => {
      await atraso();
      simulador.rotaModo(MODOS.indexOf(m));
    },
    definirSaida: async (s: Saida) => {
      await atraso();
      simulador.rotaSaida(SAIDAS.indexOf(s));
    },
    definirFase: async (f: Fase, semana: number) => {
      await atraso();
      simulador.rotaFase(FASES.indexOf(f), semana);
    },
    acertarHora: async (h: number, min: number, data?: Date) => {
      await atraso();
      simulador.acertarHora(h, min, data);
    },
    silenciar: async () => {
      await atraso();
      simulador.rotaSilenciar();
    },
    lerLimites: async () => {
      await atraso();
      return simulador.limites();
    },
    salvarLimites: async (l: Limites) => {
      await atraso();
      if (!simulador.rotaLimites(l)) throw new Error('O controlador recusou os valores');
    },
    restaurarPadrao: async () => {
      await atraso();
      simulador.rotaPadrao();
    },
  };
}
