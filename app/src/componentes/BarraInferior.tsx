// Barra de navegação inferior para telas estreitas. O Astryx não tem uma
// barra inferior; aqui o TabList do Astryx fica preso ao rodapé.

import { Tab, TabList } from '@astryxdesign/core/TabList';
import { T } from '../textos';
import { TELAS, type Tela } from '../telas/rotas';

export function BarraInferior({ tela, aoTrocar }: { tela: Tela; aoTrocar: (t: Tela) => void }) {
  return (
    <nav className="av-barra-inferior" aria-label={T.navegacao}>
      <TabList value={tela} onChange={(v) => aoTrocar(v as Tela)} layout="fill" size="lg">
        {TELAS.map((t) => (
          <Tab key={t} value={t} label={T.telas[t]} href={`#/${t}`} />
        ))}
      </TabList>
    </nav>
  );
}
