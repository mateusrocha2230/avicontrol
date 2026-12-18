// Tela principal do app Windows: leituras, controle das luzes e programa do dia.

import type { Conexao, Modo, Saida } from '../api/tipos';
import { MODOS, SAIDAS } from '../api/tipos';
import type { Controlador } from '../api/useControlador';
import { FaixaEstado } from '../componentes/FaixaEstado';
import { LinhaDoTempo } from '../componentes/LinhaDoTempo';
import { TelaLcd } from '../componentes/TelaLcd';
import { faixa, porcento, semanaOrdinal } from '../formato';
import { hhmm, horasDeLuz, minutos, porTemperatura, proximaTroca } from '../programaLuz';
import { LUZ_ACESA, NOME_FASE, NOME_FONTE, NOME_MODO, NOME_SAIDA, T } from '../textos';
import { Medidor } from './Medidor';

const TRECHO = { escuro: 'Apagar as luzes', quente: 'Luz quente', fria: 'Luz fria' } as const;

function Lampada({ tipo, acesa, demonstracao = false }: { tipo: 'quente' | 'fria'; acesa: boolean; demonstracao?: boolean }) {
  return (
    <div className="dk-lampada" data-tipo={tipo} data-acesa={acesa} data-demonstracao={demonstracao}>
      <svg viewBox="0 0 48 64" aria-hidden="true">
        <path className="dk-bulbo" d="M24 4C13 4 6 12 6 22c0 7 4 11 7 15 2 3 3 5 3 8h16c0-3 1-5 3-8 3-4 7-8 7-15C42 12 35 4 24 4Z" />
        <path className="dk-base" d="M17 49h14M18 54h12M21 59h6" />
      </svg>
      <strong>{tipo === 'quente' ? 'Luz quente' : 'Luz fria'}</strong>
      <span>{acesa ? 'Acesa' : 'Apagada'}{demonstracao ? ' (demonstração)' : ''}</span>
    </div>
  );
}

/** Escolher uma saída passa para o modo Manual; sem isso o Automático a ignora. */
async function escolherSaida(x: Conexao, s: Saida, modo: Modo | undefined): Promise<void> {
  if (modo !== 'MANUAL') await x.definirModo('MANUAL');
  await x.definirSaida(s);
}

function daquiA(m: number): string {
  const h = Math.floor(m / 60);
  const min = m % 60;
  return h ? `em ${h} h ${min} min` : `em ${min} min`;
}

export function Painel({ c }: { c: Controlador }) {
  const e = c.estado;
  const parado = !e || c.ocupado || c.semContato;
  const quente = e?.saidaAtual === 'QUENTE' || e?.saidaAtual === 'QUENTE+FRIA';
  const fria = e?.saidaAtual === 'FRIA' || e?.saidaAtual === 'QUENTE+FRIA';

  let proxima: { titulo: string; detalhe: string } = { titulo: T.semDado, detalhe: '' };
  if (e) {
    if (e.modo !== 'AUTOMATICO') {
      proxima = { titulo: NOME_MODO[e.modo], detalhe: T.programaForaDeUso(NOME_MODO[e.modo]) };
    } else {
      const agora = minutos(e.hora);
      const t = proximaTroca(e.programa, agora);
      const falta = (t.minuto - agora + 1440) % 1440 || 1440;
      proxima = { titulo: hhmm(t.minuto), detalhe: `${TRECHO[t.para]}, ${daquiA(falta)}` };
    }
  }

  return (
    <>
      <FaixaEstado estado={e} semContato={c.semContato} />
      {c.erro && <p className="dk-erro" role="alert">{T.erroComando}</p>}

      <div className="dk-grade">
        <section className="dk-cartao dk-temperatura" aria-live="polite">
          <h2>{T.temperatura}</h2>
          <Medidor temperatura={e?.temperatura ?? null} min={e?.faixa.min ?? 20} max={e?.faixa.max ?? 28} />
          <dl className="dk-dados">
            <div><dt>{T.faixaConforto}</dt><dd>{e ? faixa(e.faixa.min, e.faixa.max) : T.semDado}</dd></div>
            <div><dt>{T.sensor}</dt><dd>{e ? NOME_FONTE[e.fonte] : T.semDado}</dd></div>
          </dl>
        </section>

        <section className="dk-cartao dk-luzes">
          <h2>{T.luzAgora}</h2>
          <div className="dk-lampadas">
            <Lampada tipo="quente" acesa={!!quente} />
            <Lampada tipo="fria" acesa={!!fria} demonstracao={!!e?.friaDemonstracao} />
          </div>
          {e?.friaDemonstracao && <p className="dk-suave">{T.friaDemonstracao}</p>}
          <p className="av-oculto" aria-live="polite">{e ? LUZ_ACESA[e.saidaAtual] : T.semDado}</p>
          {e && e.modo === 'AUTOMATICO' && porTemperatura(e) && e.saidaAtual === 'QUENTE+FRIA' && (
            <p className="dk-resumo" role="status">{T.aquecendo}</p>
          )}
        </section>

        <div className="dk-pilha">
          <section className="dk-cartao">
            <h2>{T.umidade}</h2>
            <p className="dk-grande">{porcento(e?.umidade)}</p>
            <div className="dk-barra" aria-hidden="true"><div style={{ width: `${e?.umidade ?? 0}%` }} /></div>
          </section>
          <section className="dk-cartao">
            <h2>{T.proximaTroca}</h2>
            <p className="dk-grande">{proxima.titulo}</p>
            <p className="dk-suave">{proxima.detalhe}</p>
          </section>
        </div>

        <section className="dk-cartao dk-controle">
          <h2>{T.modoOperacao}</h2>
          <div className="dk-escolha" role="group" aria-label={T.modoOperacao}>
            {MODOS.map((m: Modo) => (
              <button key={m} type="button" aria-pressed={e?.modo === m} disabled={parado}
                onClick={() => c.executar((x) => x.definirModo(m))}>
                {NOME_MODO[m]}
              </button>
            ))}
          </div>
          <p className="dk-suave">{e ? T.explicacaoModo[e.modo] : ''}</p>

          <h2>{T.saidaManual}</h2>
          <div className="dk-escolha" role="group" aria-label={T.saidaManual}>
            {SAIDAS.map((s: Saida) => (
              <button key={s} type="button" aria-pressed={e?.modo === 'MANUAL' && e.saidaManual === s} disabled={parado}
                onClick={() => c.executar((x) => escolherSaida(x, s, e?.modo))}>
                {NOME_SAIDA[s]}
              </button>
            ))}
          </div>
          {e && e.modo !== 'MANUAL' && <p className="dk-suave">{T.saidaVale}</p>}
        </section>

        <section className="dk-cartao dk-lcd">
          <h2>{T.lcd}</h2>
          <TelaLcd linhas={e?.lcd ?? null} />
          <p className="dk-suave">
            {e ? (e.fase === 'FRANGO' ? `${NOME_FASE[e.fase]}, ${semanaOrdinal(e.semana)}` : NOME_FASE[e.fase]) : T.semDado}
          </p>
        </section>

        <section className="dk-cartao dk-programa">
          <h2>{T.programaHoje}</h2>
          {e && <LinhaDoTempo programa={e.programa} hora={e.horaValida ? e.hora : null} />}
          {e && <p className="dk-suave">{T.luzDas(e.programa.inicio, e.programa.fim, horasDeLuz(e.programa))} {porTemperatura(e) ? T.notaAquecimento : T.notaTemperatura}</p>}
        </section>
      </div>
    </>
  );
}
