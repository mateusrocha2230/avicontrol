// Depois do "vite build --mode pages": grava dist-pages/sw.js, um service
// worker simples para a demonstração abrir sem internet depois da primeira
// visita. Só o GitHub Pages (https) usa; o ESP32 não registra nada.

import { readdirSync, statSync, writeFileSync } from 'node:fs';
import { dirname, join, relative, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

const aqui = dirname(fileURLToPath(import.meta.url));
const dist = resolve(aqui, '..', 'dist-pages');

function listar(pasta) {
  return readdirSync(pasta).flatMap((nome) => {
    const caminho = join(pasta, nome);
    return statSync(caminho).isDirectory() ? listar(caminho) : [caminho];
  });
}

const arquivos = listar(dist).map((a) => relative(dist, a).split('\\').join('/'));
const versao = arquivos.filter((a) => a.startsWith('assets/')).sort().join('|');
const nomeCache = `galinheiro-${Buffer.from(versao).toString('base64url').slice(-16)}`;

const sw = `// Gerado por scripts/sw-pages.mjs
const CACHE = ${JSON.stringify(nomeCache)};
const ARQUIVOS = ${JSON.stringify(['./', ...arquivos])};

self.addEventListener('install', (e) => {
  e.waitUntil(caches.open(CACHE).then((c) => c.addAll(ARQUIVOS)).then(() => self.skipWaiting()));
});

self.addEventListener('activate', (e) => {
  e.waitUntil(
    caches.keys()
      .then((nomes) => Promise.all(nomes.filter((n) => n !== CACHE).map((n) => caches.delete(n))))
      .then(() => self.clients.claim()),
  );
});

// Página: rede primeiro. Arquivos com hash: cache primeiro.
self.addEventListener('fetch', (e) => {
  if (e.request.method !== 'GET') return;
  if (e.request.mode === 'navigate') {
    e.respondWith(fetch(e.request).catch(() => caches.match('./')));
    return;
  }
  e.respondWith(caches.match(e.request).then((r) => r || fetch(e.request)));
});
`;

writeFileSync(join(dist, 'sw.js'), sw);
console.log(`sw.js gravado (${arquivos.length} arquivos em cache "${nomeCache}")`);
