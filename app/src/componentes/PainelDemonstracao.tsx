// Controles que só existem na demonstração: botões virtuais MODO e SELEÇÃO,
// cenários dos sensores e a hora simulada.

import { Button } from '@astryxdesign/core/Button';
import { Heading } from '@astryxdesign/core/Heading';
import { HStack } from '@astryxdesign/core/HStack';
import { RadioList, RadioListItem } from '@astryxdesign/core/RadioList';
import { Section } from '@astryxdesign/core/Section';
import { Text } from '@astryxdesign/core/Text';
import { VStack } from '@astryxdesign/core/VStack';
import { useState } from 'react';
import type { ConexaoDemonstracao } from '../api/demonstracao';
import type { Cenario } from '../demo/simulador';
import { T } from '../textos';
import { CampoHora } from './CampoHora';

const CENARIOS: Cenario[] = ['normal', 'abaixo', 'acima', 'semDs18b20', 'semSensores'];

interface Props {
  demo: ConexaoDemonstracao;
  horaAparelho: string | null;
  aoMudar: () => void;
}

export function PainelDemonstracao({ demo, horaAparelho, aoMudar }: Props) {
  const sim = demo.simulador;
  const [cenario, setCenario] = useState<Cenario>(sim.cenario);
  const [hora, setHora] = useState('');

  const apertar = (botao: 'modo' | 'selecao') => {
    if (botao === 'modo') sim.botaoModo();
    else sim.botaoSelecao();
    aoMudar();
  };

  return (
    <Section dividers={['top']} padding={4}>
      <VStack gap={4}>
        <Heading level={2}>{T.demoTitulo}</Heading>

        <VStack gap={2}>
          <Text type="label">{T.demoBotoes}</Text>
          <HStack gap={2}>
            <Button label={T.botaoModo} onClick={() => apertar('modo')} size="lg" />
            <Button label={T.botaoSelecao} onClick={() => apertar('selecao')} size="lg" />
          </HStack>
        </VStack>

        <RadioList
          label={T.demoCenario}
          value={cenario}
          onChange={(v) => {
            setCenario(v as Cenario);
            sim.definirCenario(v as Cenario);
            aoMudar();
          }}
        >
          {CENARIOS.map((c) => (
            <RadioListItem key={c} value={c} label={T.cenarios[c]} />
          ))}
        </RadioList>

        <HStack gap={2} vAlign="end" wrap="wrap">
          <CampoHora rotulo={T.demoHora} valor={hora || horaAparelho || ''} aoMudar={setHora} />
          <Button
            label={T.demoAplicarHora}
            isDisabled={!hora}
            onClick={() => {
              if (!hora) return;
              const [h, m] = hora.split(':').map(Number);
              sim.acertarHora(h, m);
              sim.loop();
              setHora('');
              aoMudar();
            }}
          />
        </HStack>
      </VStack>
    </Section>
  );
}
