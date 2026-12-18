import { Banner } from '@astryxdesign/core/Banner';
import { Button } from '@astryxdesign/core/Button';
import { Heading } from '@astryxdesign/core/Heading';
import { HStack } from '@astryxdesign/core/HStack';
import { Section } from '@astryxdesign/core/Section';
import { Text } from '@astryxdesign/core/Text';
import { VStack } from '@astryxdesign/core/VStack';
import { useCallback, useEffect, useState } from 'react';
import type { Limites as TLimites } from '../api/tipos';
import type { Controlador } from '../api/useControlador';
import { CampoTemperatura } from '../componentes/CampoTemperatura';
import { limite, numero } from '../formato';
import {
  MINIMAS_FRANGO,
  MINIMA_POSTURA,
  lerDecimal,
  validarMaxima,
  type ErroLimite,
} from '../limites';
import { T } from '../textos';

type Resultado = 'ok' | 'erro' | 'leitura' | null;

// 7 campos: índices 0 a 5 = semanas 1 a 6, 6 = postura
const MINIMAS: number[] = [...MINIMAS_FRANGO, MINIMA_POSTURA];
const ROTULOS = [1, 2, 3, 4, 5, 6].map((s) => T.limites.semana(s)).concat(T.limites.postura);

const emTexto = (l: TLimites) => [...l.semanas, l.postura].map((v) => numero(v, 1));

export function Limites({ c }: { c: Controlador }) {
  const conexao = c.conexao;
  const [campos, setCampos] = useState<string[]>(() => Array(7).fill(''));
  const [carregado, setCarregado] = useState(false);
  const [ocupado, setOcupado] = useState(false);
  const [resultado, setResultado] = useState<Resultado>(null);
  const [tentou, setTentou] = useState(false);

  const carregar = useCallback(async () => {
    if (!conexao) return;
    try {
      setCampos(emTexto(await conexao.lerLimites()));
      setCarregado(true);
      setResultado(null);
    } catch {
      setResultado('leitura');
    }
  }, [conexao]);

  // Carrega os valores atuais do controlador ao abrir a tela
  useEffect(() => {
    if (!conexao) return;
    let vivo = true;
    conexao
      .lerLimites()
      .then((l) => {
        if (!vivo) return;
        setCampos(emTexto(l));
        setCarregado(true);
        setResultado(null);
      })
      .catch(() => vivo && setResultado('leitura'));
    return () => {
      vivo = false;
    };
  }, [conexao]);

  const valores = campos.map(lerDecimal);
  const erros: (ErroLimite | null)[] = valores.map((v, i) => validarMaxima(v, MINIMAS[i]));
  const temErro = erros.some(Boolean);
  const bloqueado = !conexao || !carregado || ocupado;

  const salvar = async () => {
    setTentou(true);
    if (!conexao || temErro) return;
    setOcupado(true);
    try {
      await conexao.salvarLimites({ semanas: valores.slice(0, 6), postura: valores[6] });
      setResultado('ok');
      setTentou(false);
      await carregar(); // mostra o que o controlador guardou
      setResultado('ok');
    } catch {
      setResultado('erro');
    } finally {
      setOcupado(false);
    }
  };

  const restaurar = async () => {
    if (!conexao) return;
    setOcupado(true);
    try {
      await conexao.restaurarPadrao();
      setTentou(false);
      await carregar();
      setResultado('ok');
    } catch {
      setResultado('erro');
    } finally {
      setOcupado(false);
    }
  };

  return (
    <VStack gap={4}>
      <Heading level={1}>{T.telas.limites}</Heading>
      <Text color="secondary">{T.limites.explicacao}</Text>

      {resultado === 'ok' && <Banner status="success" title={T.limites.salvo} />}
      {resultado === 'erro' && (
        <Banner status="error" title={T.limites.recusado} description={T.limites.recusadoDetalhe} />
      )}
      {resultado === 'leitura' && (
        <Banner status="warning" title={T.limites.semLeitura} description={T.limites.semLeituraDetalhe} />
      )}

      <Section padding={4}>
        <VStack gap={4}>
          <Heading level={2}>{T.limites.titulo}</Heading>
          {ROTULOS.map((rotulo, i) => (
            <CampoTemperatura
              key={rotulo}
              rotulo={rotulo}
              valor={campos[i]}
              aoMudar={(v) => {
                setCampos((a) => a.map((x, j) => (j === i ? v : x)));
                setResultado(null);
              }}
              minima={T.limites.minima(limite(MINIMAS[i]))}
              erro={tentou && erros[i] ? T.limites.erro[erros[i]!] : null}
              desabilitado={bloqueado}
            />
          ))}
          <HStack gap={2} wrap="wrap">
            <Button
              label={T.limites.salvar}
              variant="primary"
              size="lg"
              isDisabled={bloqueado}
              isLoading={ocupado}
              onClick={salvar}
            />
            <Button label={T.limites.restaurar} size="lg" isDisabled={bloqueado} onClick={restaurar} />
          </HStack>
          <Text color="secondary">{T.limites.nota}</Text>
        </VStack>
      </Section>
    </VStack>
  );
}
