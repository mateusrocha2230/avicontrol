// Depois do "vite build": compacta cada arquivo de dist/ em .gz e copia só
// os .gz para firmware/galinheiro_tcc/data/ (gravado no LittleFS do ESP32).
// Falha se algum caminho passar de 31 caracteres ou se o total passar de 400 KB.

import { mkdirSync, readdirSync, readFileSync, rmSync, statSync, writeFileSync } from 'node:fs';
import { dirname, join, relative, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { gzipSync, constants } from 'node:zlib';

const aqui = dirname(fileURLToPath(import.meta.url));
const dist = resolve(aqui, '..', 'dist');
const destino = resolve(aqui, '..', '..', 'firmware', 'galinheiro_tcc', 'data');
const LIMITE_TOTAL = 400 * 1024;
const LIMITE_CAMINHO = 31; // LittleFS (LFS_NAME_MAX)

function listar(pasta) {
  return readdirSync(pasta).flatMap((nome) => {
    const caminho = join(pasta, nome);
    return statSync(caminho).isDirectory() ? listar(caminho) : [caminho];
  });
}

rmSync(destino, { recursive: true, force: true });
mkdirSync(destino, { recursive: true });

let total = 0;
const erros = [];
const linhas = [];

for (const arquivo of listar(dist)) {
  const rel = relative(dist, arquivo).split('\\').join('/');
  const servido = `/${rel}.gz`;
  if (servido.length > LIMITE_CAMINHO) {
    erros.push(`Caminho longo demais para o LittleFS (${servido.length} > ${LIMITE_CAMINHO}): ${servido}`);
  }
  const gz = gzipSync(readFileSync(arquivo), { level: constants.Z_BEST_COMPRESSION });
  const saida = join(destino, `${rel}.gz`);
  mkdirSync(dirname(saida), { recursive: true });
  writeFileSync(saida, gz);
  total += gz.length;
  linhas.push(`  ${servido.padEnd(32)} ${(gz.length / 1024).toFixed(1).padStart(7)} KB`);
}

console.log(`\nArquivos para o LittleFS (${relative(process.cwd(), destino)}):`);
console.log(linhas.join('\n'));
console.log(`  ${'Total'.padEnd(32)} ${(total / 1024).toFixed(1).padStart(7)} KB (limite ${LIMITE_TOTAL / 1024} KB)\n`);

if (total > LIMITE_TOTAL) erros.push(`Total de ${(total / 1024).toFixed(1)} KB passa do limite de 400 KB.`);
if (erros.length) {
  for (const e of erros) console.error(`ERRO: ${e}`);
  process.exit(1);
}
