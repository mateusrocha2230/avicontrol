// Faixa de estado no topo da visão geral: só aparece quando há algo a dizer.
// O alarme fica numa região aria-live="assertive"; os demais avisos, "polite".

import { Banner } from '@astryxdesign/core/Banner';
import { Button } from '@astryxdesign/core/Button';
import { VStack } from '@astryxdesign/core/VStack';
import type { Estado } from '../api/tipos';
import { grau, limite } from '../formato';
import { T } from '../textos';

interface Aviso {
  chave: string;
  status: 'error' | 'warning' | 'info';
  titulo: string;
  descricao?: string;
}

function avisoDeAlarme(e: Estado): Aviso | null {
  if (!e.alarme.ativo) return null;
  const silenciar = e.alarme.silenciado ? T.silenciado : T.instrucaoSilenciar;
  if (e.alarme.tipo === 'SENSOR') {
    return {
      chave: 'sensor',
      status: 'error',
      titulo: T.falhaSensores,
      descricao: `${T.falhaSensoresDetalhe} ${silenciar}`,
    };
  }
  const valor = grau(e.temperatura);
  const titulo =
    e.alarme.tipo === 'TEMP_BAIXA'
      ? T.tempBaixa(valor, `${limite(e.faixa.min)} °C`)
      : T.tempAlta(valor, `${limite(e.faixa.max)} °C`);
  return { chave: 'temp', status: 'error', titulo, descricao: silenciar };
}

function outrosAvisos(e: Estado | null, semContato: boolean): Aviso[] {
  const lista: Aviso[] = [];
  if (semContato) {
    lista.push({ chave: 'contato', status: 'error', titulo: T.semContato, descricao: T.semContatoDetalhe });
  }
  if (!e) return lista;
  if (e.fonte === 'DHT11') {
    lista.push({ chave: 'dht', status: 'warning', titulo: T.sensorReserva, descricao: T.sensorReservaDetalhe });
  }
  if (!e.horaValida) {
    lista.push({ chave: 'rtc', status: 'warning', titulo: T.relogioInvalido, descricao: T.relogioInvalidoDetalhe });
  }
  return lista;
}

function Aviso({ aviso, acao }: { aviso: Aviso; acao?: React.ReactNode }) {
  return <Banner status={aviso.status} title={aviso.titulo} description={aviso.descricao} endContent={acao} />;
}

interface Props {
  estado: Estado | null;
  semContato: boolean;
  /** Rota /silenciar do firmware; sem ela, o botão não aparece. */
  aoSilenciar?: () => void;
}

export function FaixaEstado({ estado, semContato, aoSilenciar }: Props) {
  const alarme = estado && !semContato ? avisoDeAlarme(estado) : null;
  const outros = outrosAvisos(estado, semContato);

  return (
    <VStack gap={2}>
      <div aria-live="assertive" aria-atomic="true" className="av-regiao-aviso">
        {alarme && (
          <Aviso
            aviso={alarme}
            acao={
              aoSilenciar && !estado?.alarme.silenciado ? (
                <Button label={T.silenciarAlarme} onClick={aoSilenciar} />
              ) : undefined
            }
          />
        )}
      </div>
      <div aria-live="polite" className="av-regiao-aviso">
        {outros.length > 0 && (
          <VStack gap={2}>
            {outros.map((a) => (
              <Aviso key={a.chave} aviso={a} />
            ))}
          </VStack>
        )}
      </div>
    </VStack>
  );
}
