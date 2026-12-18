import { Heading } from '@astryxdesign/core/Heading';
import { useMediaQuery } from '@astryxdesign/core/hooks';
import { RadioList, RadioListItem } from '@astryxdesign/core/RadioList';
import { Section } from '@astryxdesign/core/Section';
import { Text } from '@astryxdesign/core/Text';
import { VStack } from '@astryxdesign/core/VStack';
import type { Modo, Saida } from '../api/tipos';
import { MODOS, SAIDAS } from '../api/tipos';
import type { Controlador } from '../api/useControlador';
import { LinhaDoTempo } from '../componentes/LinhaDoTempo';
import { horasDeLuz, porTemperatura } from '../programaLuz';
import { LUZ_ACESA, NOME_MODO, NOME_SAIDA, T } from '../textos';

export function Iluminacao({ c }: { c: Controlador }) {
  const e = c.estado;
  const bloqueado = !e || c.ocupado;
  const estreito = useMediaQuery('(max-width: 599.98px)'); // 4 opções não cabem lado a lado

  return (
    <VStack gap={4}>
      <Heading level={1}>{T.telas.iluminacao}</Heading>
      {c.erro && <Text color="secondary"><span className="av-erro" role="alert">{T.erroComando}</span></Text>}

      <Section padding={4}>
        <RadioList
          label={T.modoOperacao}
          value={e?.modo ?? ''}
          isDisabled={bloqueado}
          onChange={(v) => c.executar((x) => x.definirModo(v as Modo))}
        >
          {MODOS.map((m) => (
            <RadioListItem key={m} value={m} label={NOME_MODO[m]} description={T.explicacaoModo[m]} />
          ))}
        </RadioList>
      </Section>

      <Section padding={4}>
        <VStack gap={3}>
          <Heading level={2}>{T.saidaManual}</Heading>
          <RadioList
            label={T.saidaManual}
            isLabelHidden
            orientation={estreito ? 'vertical' : 'horizontal'}
            value={e?.modo === 'MANUAL' ? e.saidaManual : ''}
            isDisabled={bloqueado}
            onChange={(v) =>
              c.executar(async (x) => {
                // Escolher uma saída passa para o modo Manual; sem isso o Automático a ignora
                if (e?.modo !== 'MANUAL') await x.definirModo('MANUAL');
                await x.definirSaida(v as Saida);
              })
            }
          >
            {SAIDAS.map((s) => (
              <RadioListItem key={s} value={s} label={NOME_SAIDA[s]} />
            ))}
          </RadioList>
          {e && e.modo !== 'MANUAL' && <Text color="secondary">{T.saidaVale}</Text>}
          {e?.friaDemonstracao && <Text color="secondary">{T.friaDemonstracao}</Text>}
          <Text>
            {T.luzAgora}: {e ? <span className="av-luz" data-saida={e.saidaAtual}>{LUZ_ACESA[e.saidaAtual]}</span> : T.semDado}
          </Text>
        </VStack>
      </Section>

      <Section padding={4}>
        <VStack gap={3}>
          <Heading level={2}>{T.programaHoje}</Heading>
          {e ? (
            <>
              <LinhaDoTempo programa={e.programa} hora={e.horaValida ? e.hora : null} />
              <Text color="secondary">{T.luzDas(e.programa.inicio, e.programa.fim, horasDeLuz(e.programa))}</Text>
            </>
          ) : (
            <Text color="secondary">{T.semDado}</Text>
          )}
          <Text weight="medium">{e && porTemperatura(e) ? T.notaAquecimento : T.notaTemperatura}</Text>
        </VStack>
      </Section>
    </VStack>
  );
}
