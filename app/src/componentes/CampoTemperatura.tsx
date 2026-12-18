// Campo de temperatura: texto com teclado decimal (aceita ponto ou vírgula),
// dentro do Field do Astryx, com a mínima fixa ao lado e o erro embaixo.

import { Field } from '@astryxdesign/core/Field';
import { HStack } from '@astryxdesign/core/HStack';
import { Text } from '@astryxdesign/core/Text';
import { VStack } from '@astryxdesign/core/VStack';
import { useId } from 'react';

interface Props {
  rotulo: string;
  valor: string;
  aoMudar: (v: string) => void;
  minima: string; // já formatada, ex.: "mín. 32 °C"
  erro?: string | null;
  desabilitado?: boolean;
}

export function CampoTemperatura({ rotulo, valor, aoMudar, minima, erro, desabilitado }: Props) {
  const id = useId();
  const idErro = `${id}-erro`;
  return (
    <VStack gap={1}>
      <HStack gap={3} vAlign="end" wrap="wrap">
        <Field label={rotulo} inputID={id} isDisabled={desabilitado}>
          <input
            id={id}
            className="av-campo-hora"
            type="text"
            inputMode="decimal"
            value={valor}
            disabled={desabilitado}
            aria-invalid={erro ? true : undefined}
            aria-describedby={erro ? idErro : undefined}
            onChange={(ev) => aoMudar(ev.target.value)}
          />
        </Field>
        <Text color="secondary" hasTabularNumbers>{minima}</Text>
      </HStack>
      {erro && (
        <Text>
          <span id={idErro} className="av-erro" role="alert">{erro}</span>
        </Text>
      )}
    </VStack>
  );
}
