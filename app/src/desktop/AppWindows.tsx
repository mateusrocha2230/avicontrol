// App Windows: procura o controlador sozinho, mostra como conectar enquanto
// não encontra e só usa dados simulados se a pessoa pedir.

import { Theme } from '@astryxdesign/core/theme';
import { useEffect, useMemo, useState } from 'react';
import { criarConexaoDemonstracao, type ConexaoDemonstracao } from '../api/demonstracao';
import type { Conexao } from '../api/tipos';
import { useLeitura } from '../api/useControlador';
import { defaultThemeSlug, themes } from '../astryx-themes';
import { PainelDemonstracao } from '../componentes/PainelDemonstracao';
import { Aparelho } from '../telas/Aparelho';
import { Limites } from '../telas/Limites';
import { Lote } from '../telas/Lote';
import { T } from '../textos';
import { criarConexaoWindows } from './conexaoWindows';
import { Painel } from './Painel';

const TELAS = [
  { id: 'painel', nome: 'Painel', icone: 'M4 4h7v9H4zM13 4h7v5h-7zM13 11h7v9h-7zM4 15h7v5H4z' },
  { id: 'lote', nome: T.telas.lote, icone: 'M12 3c4 0 7 5.5 7 10a7 7 0 0 1-14 0c0-4.5 3-10 7-10z' },
  { id: 'limites', nome: T.telas.limites, icone: 'M12 3v12M8 11l4 4 4-4M5 20h14' },
  { id: 'aparelho', nome: T.telas.aparelho, icone: 'M7 7h10v10H7zM10 2v5M14 2v5M10 17v5M14 17v5M2 10h5M2 14h5M17 10h5M17 14h5' },
] as const;

export function AppWindows() {
  const ponte = window.galinheiro;
  const aparelho = useMemo(() => (ponte ? criarConexaoWindows(ponte) : null), [ponte]);
  const [demo, setDemo] = useState<ConexaoDemonstracao | null>(null);
  const conexao: Conexao | null = demo ?? aparelho;
  return (
    <Theme theme={themes[defaultThemeSlug]}>
      {/* a troca de origem recomeça a leitura do zero */}
      <Janela
        key={demo ? 'demo' : 'aparelho'}
        conexao={conexao}
        demo={demo}
        iniciarDemo={() => setDemo(criarConexaoDemonstracao())}
        sairDemo={() => {
          demo?.parar();
          setDemo(null);
        }}
      />
    </Theme>
  );
}

interface Props {
  conexao: Conexao | null;
  demo: ConexaoDemonstracao | null;
  iniciarDemo: () => void;
  sairDemo: () => void;
}

function Janela({ conexao, demo, iniciarDemo, sairDemo }: Props) {
  const c = { ...useLeitura(conexao, false), demo };
  const [tela, setTela] = useState<(typeof TELAS)[number]['id']>('painel');
  const [avisoRede, setAvisoRede] = useState('');
  const [agora, setAgora] = useState(() => new Date());

  useEffect(() => {
    const t = setInterval(() => setAgora(new Date()), 1000);
    return () => clearInterval(t);
  }, []);

  const situacao = demo
    ? { tipo: 'demo', texto: T.origemDemonstracao }
    : c.estado && !c.semContato
      ? { tipo: 'ligado', texto: 'Conectado' }
      : { tipo: 'procurando', texto: c.estado ? T.semContato : T.procurando };

  const conectarRede = async () => {
    setAvisoRede('Conectando...');
    const r = await window.galinheiro?.conectarRede();
    setAvisoRede(r?.mensagem ?? '');
  };

  return (
    <div className="dk">
      <aside className="dk-lateral">
        <div className="dk-marca-app">
          <strong>{T.produto}</strong>
          <span>{T.subtitulo}</span>
        </div>
        <nav aria-label={T.navegacao}>
          {TELAS.map((t) => (
            <button key={t.id} type="button" aria-current={tela === t.id ? 'page' : undefined} onClick={() => setTela(t.id)}>
              <svg viewBox="0 0 24 24" aria-hidden="true"><path d={t.icone} /></svg>
              {t.nome}
            </button>
          ))}
        </nav>
        <div className="dk-situacao-conexao" data-tipo={situacao.tipo} role="status">
          <span aria-hidden="true" />
          {situacao.texto}
        </div>
      </aside>

      <main className="dk-conteudo">
        <header className="dk-topo">
          <h1>{TELAS.find((t) => t.id === tela)!.nome}</h1>
          <div>
            <strong>{c.estado?.hora ?? T.semDado}</strong>
            <span>{T.horaAparelho}</span>
          </div>
          <div>
            <strong>{agora.toLocaleTimeString('pt-BR', { hour: '2-digit', minute: '2-digit' })}</strong>
            <span>Hora do computador</span>
          </div>
        </header>

        {demo && (
          <div className="dk-faixa-demo">
            <span>{T.demonstracao}. Nenhum comando vai para o aparelho.</span>
            <button type="button" onClick={sairDemo}>Sair da demonstração</button>
          </div>
        )}

        {!demo && !c.estado ? (
          <section className="dk-cartao dk-conectar">
            <h2>Conecte o computador ao controlador</h2>
            <ol>
              <li>Ligue o controlador na energia.</li>
              <li>Conecte o computador à rede Wi-Fi <strong>Galinheiro-TCC</strong>.</li>
              <li>O painel aparece sozinho em poucos segundos.</li>
            </ol>
            <div className="dk-acoes">
              <button type="button" className="dk-primario" onClick={conectarRede}>Conectar à rede Galinheiro-TCC</button>
              <button type="button" onClick={() => window.galinheiro?.abrirRedes()}>Abrir as redes do Windows</button>
              <button type="button" onClick={iniciarDemo}>Ver demonstração</button>
            </div>
            <p className="dk-suave" role="status">{avisoRede}</p>
          </section>
        ) : (
          <>
            {tela === 'painel' && <Painel c={c} />}
            {tela === 'lote' && <div className="dk-formulario"><Lote c={c} /></div>}
            {tela === 'limites' && <div className="dk-formulario"><Limites c={c} /></div>}
            {tela === 'aparelho' && <div className="dk-formulario"><Aparelho c={c} /></div>}
            {demo && tela === 'painel' && (
              <div className="dk-cartao">
                <PainelDemonstracao demo={demo} horaAparelho={c.estado?.hora ?? null} aoMudar={c.atualizar} />
              </div>
            )}
          </>
        )}
      </main>
    </div>
  );
}
