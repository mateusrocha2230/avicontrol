// App Windows do Galinheiro TCC. A janela mostra o painel compilado (pasta
// tela/) e este processo faz os pedidos HTTP ao ESP32. Nada usa a internet.

const { app, BrowserWindow, ipcMain, shell } = require('electron');
const { execFile } = require('node:child_process');
const { writeFileSync, rmSync } = require('node:fs');
const { join } = require('node:path');

const ENDERECO = process.env.GALINHEIRO_URL || 'http://192.168.4.1';
const REDE = 'Galinheiro-TCC';
const SENHA = 'ifrn2026'; // a mesma do firmware

// Só as rotas que o firmware tem
const ROTAS = /^\/(api\/estado|(modo|saida|fase|hora|silenciar)\?[a-z0-9=&]+)$/;

// Rotas de limites: respondem 303 (lemos o Location) ou HTML (/config)
const ROTAS_BRUTAS = /^\/(config|padrao|limites\?[a-z0-9=&.]+)$/;

ipcMain.on('endereco', (ev) => { ev.returnValue = ENDERECO; });

ipcMain.handle('pedir', async (_ev, caminho) => {
  if (typeof caminho !== 'string' || !ROTAS.test(caminho)) throw new Error('Rota não permitida');
  const r = await fetch(ENDERECO + caminho, { signal: AbortSignal.timeout(2500), redirect: 'error' });
  return { status: r.status, corpo: await r.json().catch(() => null) };
});

ipcMain.handle('pedir-bruto', async (_ev, caminho) => {
  if (typeof caminho !== 'string' || !ROTAS_BRUTAS.test(caminho)) throw new Error('Rota não permitida');
  const r = await fetch(ENDERECO + caminho, { signal: AbortSignal.timeout(2500), redirect: 'manual' });
  return { status: r.status, location: r.headers.get('location'), texto: await r.text() };
});

const netsh = (args) =>
  new Promise((ok, erro) => {
    execFile('netsh', args, { windowsHide: true }, (e, saida) => (e ? erro(new Error(saida || e.message)) : ok(saida)));
  });

// Só roda quando a pessoa clica em "Conectar à rede Galinheiro-TCC"
ipcMain.handle('conectar-rede', async () => {
  const perfil = join(app.getPath('temp'), 'galinheiro-wifi.xml');
  writeFileSync(perfil, `<?xml version="1.0"?>
<WLANProfile xmlns="http://www.microsoft.com/networking/WLAN/profile/v1">
  <name>${REDE}</name>
  <SSIDConfig><SSID><name>${REDE}</name></SSID></SSIDConfig>
  <connectionType>ESS</connectionType>
  <connectionMode>manual</connectionMode>
  <MSM><security>
    <authEncryption><authentication>WPA2PSK</authentication><encryption>AES</encryption><useOneX>false</useOneX></authEncryption>
    <sharedKey><keyType>passPhrase</keyType><protected>false</protected><keyMaterial>${SENHA}</keyMaterial></sharedKey>
  </security></MSM>
</WLANProfile>`);
  try {
    await netsh(['wlan', 'add', 'profile', `filename=${perfil}`, 'user=current']);
    await netsh(['wlan', 'connect', `name=${REDE}`]);
    return { ok: true, mensagem: 'Pedido de conexão enviado. Aguarde alguns segundos.' };
  } catch {
    return { ok: false, mensagem: 'Não foi possível conectar. Verifique se o Wi-Fi está ligado e o controlador por perto.' };
  } finally {
    rmSync(perfil, { force: true });
  }
});

ipcMain.handle('abrir-redes', () => shell.openExternal('ms-settings:network-wifi'));

function criarJanela() {
  const janela = new BrowserWindow({
    width: 1280,
    height: 860,
    minWidth: 960,
    minHeight: 640,
    autoHideMenuBar: true,
    title: 'Galinheiro TCC',
    webPreferences: { preload: join(__dirname, 'preload.cjs'), sandbox: true, contextIsolation: true, backgroundThrottling: false },
  });
  janela.setMenu(null);
  // O único link externo é a página simples do aparelho
  janela.webContents.setWindowOpenHandler(({ url }) => {
    if (url.startsWith(`${ENDERECO}/`)) shell.openExternal(url);
    return { action: 'deny' };
  });
  janela.webContents.on('will-navigate', (ev) => ev.preventDefault());
  janela.loadFile(join(__dirname, 'tela', 'desktop.html'));
}

if (!app.requestSingleInstanceLock()) app.quit();
else {
  app.on('second-instance', () => BrowserWindow.getAllWindows()[0]?.focus());
  app.whenReady().then(criarJanela);
  app.on('window-all-closed', () => app.quit());
}
