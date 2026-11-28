/* AviControl - service worker: guarda o aplicativo no celular para abrir sem internet.
 * As chamadas /api/ nunca passam pelo cache. Ao publicar uma nova versão, troque VERSAO. */
var VERSAO = 'avicontrol-v2';
var ARQUIVOS = ['./', 'index.html', 'app.css', 'app.js', 'manifest.webmanifest', 'icone.svg', 'icone-192.png', 'icone-512.png'];

self.addEventListener('install', function (e) {
  e.waitUntil(caches.open(VERSAO).then(function (c) { return c.addAll(ARQUIVOS); }).then(function () { return self.skipWaiting(); }));
});

self.addEventListener('activate', function (e) {
  e.waitUntil(caches.keys().then(function (chaves) {
    return Promise.all(chaves.filter(function (k) { return k !== VERSAO; }).map(function (k) { return caches.delete(k); }));
  }).then(function () { return self.clients.claim(); }));
});

// Responde do cache na hora e atualiza o cache em segundo plano
self.addEventListener('fetch', function (e) {
  var req = e.request;
  var url = new URL(req.url);
  if (req.method !== 'GET' || url.origin !== self.location.origin || url.pathname.indexOf('/api/') >= 0) return;
  e.respondWith(caches.open(VERSAO).then(function (cache) {
    return cache.match(req, { ignoreSearch: true }).then(function (guardado) {
      var rede = fetch(req).then(function (resp) {
        if (resp && resp.ok) cache.put(req, resp.clone());
        return resp;
      }).catch(function () { return guardado; });
      return guardado || rede;
    });
  }));
});
