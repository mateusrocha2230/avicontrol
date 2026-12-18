import { Button } from '@astryxdesign/core/Button';
import { Heading } from '@astryxdesign/core/Heading';
import { HStack } from '@astryxdesign/core/HStack';
import { RadioList, RadioListItem } from '@astryxdesign/core/RadioList';
import { Section } from '@astryxdesign/core/Section';
import { Text } from '@astryxdesign/core/Text';
import { VStack } from '@astryxdesign/core/VStack';
import { useState } from 'react';
import type { Fase } from '../api/tipos';
import { FASES } from '../api/tipos';
import type { Controlador } from '../api/useControlador';
import { useLimites } from '../api/useLimites';
import { TabelaSimples } from '../componentes/TabelaSimples';
import { faixaFrango } from '../demo/simulador';
import { faixa } from '../formato';
import { NOME_FASE, T } from '../textos';

export function Lote({ c }: { c: Controlador }) {
  const e = c.estado;
  const limites = useLimites(c.conexao, e?.faixa.max);
  // Rascunho: enquanto nada foi escolhido, mostra o valor do controlador
  const [faseEscolhida, setFase] = useState<Fase | null>(null);
  const [semanaEscolhida, setSemana] = useState<number | null>(null);
  const fase = faseEscolhida ?? e?.fase ?? null;
  const semana = semanaEscolhida ?? e?.semana ?? null;

  const mudou = e != null && fase != null && semana != null &&
    (fase !== e.fase || (fase === 'FRANGO' && semana !== e.semana));

  const aplicar = async () => {
    if (fase == null || semana == null) return;
    const ok = await c.executar((x) => x.definirFase(fase, semana));
    if (ok) {
      setFase(null);
      setSemana(null);
    }
  };

  const semanaAtual = e?.fase === 'FRANGO' ? e.semana : null;

  return (
    <VStack gap={4}>
      <Heading level={1}>{T.telas.lote}</Heading>
      {c.erro && <Text><span className="av-erro" role="alert">{T.erroComando}</span></Text>}

      <Section padding={4}>
        <VStack gap={4}>
          <RadioList
            label={T.faseLote}
            value={fase ?? ''}
            isDisabled={!e || c.ocupado}
            onChange={(v) => setFase(v as Fase)}
          >
            {FASES.map((f) => (
              <RadioListItem key={f} value={f} label={NOME_FASE[f]} />
            ))}
          </RadioList>

          {fase === 'FRANGO' && (
            <RadioList
              label={T.semana}
              orientation="horizontal"
              value={semana != null ? String(semana) : ''}
              isDisabled={!e || c.ocupado}
              onChange={(v) => setSemana(Number(v))}
            >
              {[1, 2, 3, 4, 5, 6].map((s) => (
                <RadioListItem key={s} value={String(s)} label={`${s}ª`} />
              ))}
            </RadioList>
          )}

          <HStack>
            <Button
              label={T.aplicar}
              variant="primary"
              size="lg"
              isDisabled={!mudou}
              isLoading={c.ocupado}
              onClick={aplicar}
            />
          </HStack>
        </VStack>
      </Section>

      <Section padding={4}>
        <VStack gap={3}>
          <Heading level={2}>{T.tabela1}</Heading>
          <TabelaSimples
            titulo={T.tabela1}
            colunas={[T.colSemana, T.colFaixa, T.colAtual]}
            linhas={faixaFrango.map(([min, padrao], i) => [
              `${i + 1}ª`,
              faixa(min, limites?.semanas[i] ?? padrao),
              semanaAtual === i + 1 ? T.atual : '',
            ])}
            destaque={semanaAtual != null ? semanaAtual - 1 : null}
          />
        </VStack>
      </Section>

      <Section padding={4}>
        <VStack gap={3}>
          <Heading level={2}>{T.quadro3}</Heading>
          <TabelaSimples
            titulo={T.quadro3}
            colunas={[T.colFase, T.colLuz, T.colHoras, T.colAlarme]}
            linhas={T.quadro3Linhas}
          />
          <Text color="secondary">{T.definidoNoFirmware}</Text>
          <Text color="secondary">{T.notaAquecimento}</Text>
        </VStack>
      </Section>
    </VStack>
  );
}
