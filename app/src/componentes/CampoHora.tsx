// Campo de hora nativo (<input type="time">) dentro do Field do Astryx.
// O TimeInput do Astryx traz calendário e folha inferior (BottomSheet),
// pesados demais para o limite de 400 KB do LittleFS.

import { Field } from '@astryxdesign/core/Field';
import { useId } from 'react';

interface Props {
  rotulo: string;
  valor: string; // "HH:MM" ou ""
  aoMudar: (v: string) => void;
  desabilitado?: boolean;
}

export function CampoHora({ rotulo, valor, aoMudar, desabilitado }: Props) {
  const id = useId();
  return (
    <Field label={rotulo} inputID={id} isDisabled={desabilitado}>
      <input
        id={id}
        className="av-campo-hora"
        type="time"
        step={60}
        value={valor}
        disabled={desabilitado}
        onChange={(ev) => aoMudar(ev.target.value)}
      />
    </Field>
  );
}
