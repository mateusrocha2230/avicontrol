import { Button } from '@astryxdesign/core/Button';
import { Heading } from '@astryxdesign/core/Heading';
import { HStack } from '@astryxdesign/core/HStack';
import { Link } from '@astryxdesign/core/Link';
import { MetadataList, MetadataListItem } from '@astryxdesign/core/MetadataList';
import { Section } from '@astryxdesign/core/Section';
import { Text } from '@astryxdesign/core/Text';
import { VStack } from '@astryxdesign/core/VStack';
import { useEffect, useState } from 'react';
import type { Controlador } from '../api/useControlador';
import { CampoHora } from '../componentes/CampoHora';
import { TabelaSimples } from '../componentes/TabelaSimples';
import { grau, horaMinuto, porcento } from '../formato';
import { minutos } from '../programaLuz';
import { NOME_FONTE, T } from '../textos';

/** Diferença em minutos entre o aparelho e o celular (positiva = adiantado). */
function diferencaMinutos(horaAparelho: string, celular: Date): number {
  const d = minutos(horaAparelho) - (celular.getHours() * 60 + celular.getMinutes());
  return ((d + 720 + 1440) % 1440) - 720; // de -12 h a +12 h
}

function useRelogioCelular(): Date {
  const [agora, setAgora] = useState(() => new Date());
  useEffect(() => {
    const t = setInterval(() => setAgora(new Date()), 1000);
    return () => clearInterval(t);
  }, []);
  return agora;
}

export function Aparelho({ c }: { c: Controlador }) {
  const e = c.estado;
  const celular = useRelogioCelular();
  const [horaManual, setHoraManual] = useState('');
  const bloqueado = !e || c.ocupado;

  let diferenca: string = T.semDado;
  if (e && e.horaValida) {
    const d = diferencaMinutos(e.hora, celular);
    diferenca = d === 0 ? T.semDiferenca : d > 0 ? T.adiantado(d) : T.atrasado(-d);
  }

  const enviar = (h: number, m: number, data?: Date) => c.executar((x) => x.acertarHora(h, m, data));
  const ehAparelho = c.conexao?.tipo === 'aparelho';

  return (
    <VStack gap={4}>
      <Heading level={1}>{T.telas.aparelho}</Heading>
      {c.erro && <Text><span className="av-erro" role="alert">{T.erroComando}</span></Text>}

      <Section padding={4}>
        <VStack gap={4}>
          <Heading level={2}>{T.relogio}</Heading>
          <MetadataList>
            <MetadataListItem label={T.horaAparelho}>
              <Text hasTabularNumbers>{e ? `${e.hora} · ${e.data}` : T.semDado}</Text>
            </MetadataListItem>
            <MetadataListItem label={T.horaCelular}>
              <Text hasTabularNumbers>{horaMinuto(celular)}</Text>
            </MetadataListItem>
            <MetadataListItem label={T.diferenca}>{diferenca}</MetadataListItem>
          </MetadataList>

          <HStack>
            <Button
              label={T.usarHoraCelular}
              variant="primary"
              size="lg"
              isDisabled={bloqueado}
              onClick={() => {
                const agora = new Date();
                enviar(agora.getHours(), agora.getMinutes(), agora); // data e segundos também
              }}
            />
          </HStack>

          <HStack gap={2} vAlign="end" wrap="wrap">
            <CampoHora
              rotulo={T.acertarManual}
              valor={horaManual}
              aoMudar={setHoraManual}
              desabilitado={bloqueado}
            />
            <Button
              label={T.enviarHora}
              size="lg"
              isDisabled={bloqueado || !horaManual}
              onClick={async () => {
                if (!horaManual) return;
                const [h, m] = horaManual.split(':').map(Number);
                if (await enviar(h, m)) setHoraManual('');
              }}
            />
          </HStack>
          <Text color="secondary">{T.notaRelogio}</Text>
        </VStack>
      </Section>

      <Section padding={4}>
        <VStack gap={3}>
          <Heading level={2}>{T.sensores}</Heading>
          <MetadataList>
            <MetadataListItem label={T.leituraEmUso}>
              <Text hasTabularNumbers>
                {e ? `${grau(e.temperatura)} · ${NOME_FONTE[e.fonte]}` : T.semDado}
              </Text>
            </MetadataListItem>
            <MetadataListItem label={T.umidadeDht}>
              <Text hasTabularNumbers>{porcento(e?.umidade)}</Text>
            </MetadataListItem>
          </MetadataList>
        </VStack>
      </Section>

      <Section padding={4}>
        <VStack gap={3}>
          <Heading level={2}>{T.conexao}</Heading>
          <MetadataList>
            <MetadataListItem label={T.origemDados}>
              {c.conexao ? (ehAparelho ? T.origemAparelho : T.origemDemonstracao) : T.procurando}
            </MetadataListItem>
            <MetadataListItem label={T.endereco}>{ehAparelho ? (c.conexao?.endereco?.replace('http://', '') ?? location.host) : T.semDado}</MetadataListItem>
            <MetadataListItem label={T.versaoApi}>{e?.versao ?? T.semDado}</MetadataListItem>
            {ehAparelho && (
              <MetadataListItem label={T.paginaSimples}>
                <Link href={`${c.conexao?.endereco ?? ''}/simples`} target="_blank">{T.abrirPaginaSimples}</Link>
              </MetadataListItem>
            )}
          </MetadataList>
        </VStack>
      </Section>

      <Section padding={4}>
        <VStack gap={3}>
          <Heading level={2}>{T.pecas}</Heading>
          <TabelaSimples titulo={T.pecas} colunas={[T.colPeca, T.colLigacao]} linhas={T.pecasLinhas} />
          <Text color="secondary">{T.notaReserva}</Text>
        </VStack>
      </Section>
    </VStack>
  );
}
