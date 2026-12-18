import { Grid } from '@astryxdesign/core/Grid';
import { Heading } from '@astryxdesign/core/Heading';
import { MetadataList, MetadataListItem } from '@astryxdesign/core/MetadataList';
import { Section } from '@astryxdesign/core/Section';
import { Text } from '@astryxdesign/core/Text';
import { VStack } from '@astryxdesign/core/VStack';
import type { Controlador } from '../api/useControlador';
import { FaixaEstado } from '../componentes/FaixaEstado';
import { IndicadorFaixa } from '../componentes/IndicadorFaixa';
import { posicaoNaFaixa } from '../faixa';
import { PainelDemonstracao } from '../componentes/PainelDemonstracao';
import { TelaLcd } from '../componentes/TelaLcd';
import { faixa, grau, horaMinutoSegundo, porcento, semanaOrdinal } from '../formato';
import { hhmm, minutos, proximaTroca } from '../programaLuz';
import { LUZ_ACESA, NOME_FASE, NOME_FONTE, NOME_MODO, T } from '../textos';

const NOME_TRECHO = { escuro: 'luzes apagadas', quente: 'luz quente', fria: 'luz fria' } as const;

export function Visao({ c }: { c: Controlador }) {
  const e = c.estado;
  const posicao =
    e && e.temperatura != null ? posicaoNaFaixa(e.temperatura, e.faixa.min, e.faixa.max) : null;

  let proxima: string = T.semDado;
  if (e) {
    if (e.modo === 'AUTOMATICO') {
      const t = proximaTroca(e.programa, minutos(e.hora));
      proxima = `${hhmm(t.minuto)} · ${NOME_TRECHO[t.para]}`;
    } else {
      proxima = T.programaForaDeUso(NOME_MODO[e.modo]);
    }
  }

  const fase = e ? (e.fase === 'FRANGO' ? `${NOME_FASE[e.fase]}, ${semanaOrdinal(e.semana)}` : NOME_FASE[e.fase]) : T.semDado;

  return (
    <VStack gap={4}>
      <Heading level={1}>{T.telas.visao}</Heading>
      <FaixaEstado estado={e} semContato={c.semContato} aoSilenciar={c.ocupado ? undefined : () => c.executar((x) => x.silenciar())} />

      <Grid columns={{ minWidth: 300, max: 2 }} gap={4}>
        <Section padding={4}>
          <VStack gap={3} >
            <Text type="label" color="secondary">{T.temperatura}</Text>
            <div aria-live="polite" className="av-leitura">
              <Text type="display-1" weight="semibold" hasTabularNumbers>
                {grau(e?.temperatura)}
              </Text>
              {posicao && (
                <Text type="large" weight="medium" display="block" color="primary">
                  <span className="av-posicao" data-posicao={posicao}>{T.posicaoNaFaixa[posicao]}</span>
                </Text>
              )}
            </div>
            {e && <IndicadorFaixa temperatura={e.temperatura} min={e.faixa.min} max={e.faixa.max} />}
            <MetadataList>
              <MetadataListItem label={T.faixaConforto}>{e ? faixa(e.faixa.min, e.faixa.max) : T.semDado}</MetadataListItem>
              <MetadataListItem label={T.sensor}>{e ? NOME_FONTE[e.fonte] : T.semDado}</MetadataListItem>
            </MetadataList>
          </VStack>
        </Section>

        <Section padding={4}>
          <div aria-live="polite">
            <MetadataList>
              <MetadataListItem label={T.umidade}>
                <Text hasTabularNumbers>{porcento(e?.umidade)}</Text>
              </MetadataListItem>
              <MetadataListItem label={T.luzAgora}>
                {e ? <span className="av-luz" data-saida={e.saidaAtual}>{LUZ_ACESA[e.saidaAtual]}</span> : T.semDado}
              </MetadataListItem>
              <MetadataListItem label={T.modo}>{e ? NOME_MODO[e.modo] : T.semDado}</MetadataListItem>
              <MetadataListItem label={T.faseLote}>{fase}</MetadataListItem>
              <MetadataListItem label={T.proximaTroca}>{proxima}</MetadataListItem>
            </MetadataList>
          </div>
        </Section>
      </Grid>

      <Section padding={4}>
        <VStack gap={3}>
          <Heading level={2}>{T.lcd}</Heading>
          <TelaLcd linhas={e?.lcd ?? null} />
          <Text type="supporting" color="secondary" hasTabularNumbers>
            {T.horaAparelho}: {e ? `${e.hora} · ${e.data}` : T.semDado}
            {' · '}
            {T.atualizadoAs} {c.atualizadoEm ? horaMinutoSegundo(c.atualizadoEm) : T.semDado}
          </Text>
        </VStack>
      </Section>

      {c.demo && <PainelDemonstracao demo={c.demo} horaAparelho={e?.hora ?? null} aoMudar={c.atualizar} />}
    </VStack>
  );
}
