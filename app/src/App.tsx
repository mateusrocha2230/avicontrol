import { AppShell } from '@astryxdesign/core/AppShell';
import { Banner } from '@astryxdesign/core/Banner';
import { useMediaQuery } from '@astryxdesign/core/hooks';
import { SideNav, SideNavHeading, SideNavItem } from '@astryxdesign/core/SideNav';
import { Theme } from '@astryxdesign/core/theme';
import { VStack } from '@astryxdesign/core/VStack';
import { useControlador } from './api/useControlador';
import { defaultThemeSlug, themes } from './astryx-themes';
import { BarraInferior } from './componentes/BarraInferior';
import { Aparelho } from './telas/Aparelho';
import { Iluminacao } from './telas/Iluminacao';
import { Limites } from './telas/Limites';
import { Lote } from './telas/Lote';
import { TELAS, useTela } from './telas/rotas';
import { Visao } from './telas/Visao';
import { T } from './textos';

// Mesmo ponto do tema (md = 900 px): abaixo dele, barra inferior
const ESTREITO = '(max-width: 899.98px)';

export default function App() {
  const c = useControlador();
  const [tela, ir] = useTela();
  const estreito = useMediaQuery(ESTREITO);

  const lateral = (
    <SideNav
      aria-label={T.navegacao}
      header={
        <SideNavHeading
          heading={T.produto}
          subheading={c.conexao?.tipo === 'demonstracao' ? T.origemDemonstracao : T.subtitulo}
        />
      }
    >
      {TELAS.map((t) => (
        <SideNavItem
          key={t}
          label={T.telas[t]}
          href={`#/${t}`}
          isSelected={tela === t}
          onClick={() => ir(t)}
        />
      ))}
    </SideNav>
  );

  const faixaDemo = c.demo ? (
    <Banner status="info" container="section" title={T.demonstracao} description={T.demonstracaoDetalhe} />
  ) : undefined;

  return (
    <Theme theme={themes[defaultThemeSlug]}>
      <AppShell
        height="auto"
        variant="section"
        contentPadding={4}
        banner={faixaDemo}
        sideNav={lateral}
        mobileNav={{ hasToggle: false, breakpoint: 'md' }}
      >
        <VStack maxWidth={1040} gap={0}>
          {tela === 'visao' && <Visao c={c} />}
          {tela === 'iluminacao' && <Iluminacao c={c} />}
          {tela === 'lote' && <Lote c={c} />}
          {tela === 'limites' && <Limites c={c} />}
          {tela === 'aparelho' && <Aparelho c={c} />}
        </VStack>
        {estreito && <div className="av-espaco-barra" aria-hidden="true" />}
      </AppShell>
      {estreito && <BarraInferior tela={tela} aoTrocar={ir} />}
    </Theme>
  );
}
