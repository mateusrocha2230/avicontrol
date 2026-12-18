// Formato de GET /api/estado (firmware galinheiro_tcc.ino, função enviarEstado).
// A demonstração devolve exatamente o mesmo formato.

export type Modo = 'AUTOMATICO' | 'MANUAL' | 'MONITORAMENTO';
export type Saida = 'DESLIGADA' | 'QUENTE' | 'FRIA' | 'QUENTE+FRIA';
export type Fase = 'FRANGO' | 'POSTURA';
export type Fonte = 'DS18B20' | 'DHT11' | 'NENHUMA';
export type TipoAlarme = 'NENHUM' | 'SENSOR' | 'TEMP_BAIXA' | 'TEMP_ALTA';

/** Temperatura máxima por semana do frango (1ª a 6ª) e da fase postura. */
export interface Limites {
  semanas: number[]; // 6 valores
  postura: number;
}

export interface Estado {
  versao: string;
  hora: string; // "HH:MM"
  data: string; // "DD/MM/AAAA"
  horaValida: boolean;
  modo: Modo;
  saidaAtual: Saida;
  saidaManual: Saida;
  fase: Fase;
  semana: number;
  temperatura: number | null;
  umidade: number | null;
  fonte: Fonte;
  faixa: { min: number; max: number };
  programa: { inicio: string; fim: string; transicao: number };
  alarme: { ativo: boolean; tipo: TipoAlarme; silenciado: boolean };
  /** Lâmpada fria só em demonstração: o relé dela fica desligado (FRIA_SO_DEMONSTRACAO). */
  friaDemonstracao?: boolean;
  lcd: [string, string];
}

// Índices usados nas rotas do firmware (mesma ordem dos enums do .ino)
export const MODOS: Modo[] = ['AUTOMATICO', 'MANUAL', 'MONITORAMENTO'];
export const SAIDAS: Saida[] = ['DESLIGADA', 'QUENTE', 'FRIA', 'QUENTE+FRIA'];
export const FASES: Fase[] = ['FRANGO', 'POSTURA'];

/** O que o painel precisa de quem fornece os dados (aparelho ou demonstração). */
export interface Conexao {
  tipo: 'aparelho' | 'demonstracao';
  /** Endereço do aparelho quando o painel não é servido por ele (app Windows). */
  endereco?: string;
  lerEstado(): Promise<Estado>;
  definirModo(m: Modo): Promise<void>;
  definirSaida(s: Saida): Promise<void>;
  definirFase(f: Fase, semana: number): Promise<void>;
  acertarHora(h: number, min: number): Promise<void>;
  lerLimites(): Promise<Limites>;
  /** Rejeita se o controlador recusar os valores (redirecionamento com erro=1). */
  salvarLimites(l: Limites): Promise<void>;
  restaurarPadrao(): Promise<void>;
}

/** Confere se um objeto recebido tem a forma de Estado. */
export function ehEstado(v: unknown): v is Estado {
  if (typeof v !== 'object' || v === null) return false;
  const e = v as Record<string, unknown>;
  return (
    typeof e.versao === 'string' &&
    typeof e.hora === 'string' &&
    typeof e.modo === 'string' &&
    typeof e.saidaAtual === 'string' &&
    typeof e.faixa === 'object' &&
    typeof e.programa === 'object' &&
    typeof e.alarme === 'object' &&
    Array.isArray(e.lcd)
  );
}
