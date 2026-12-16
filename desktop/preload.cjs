const { contextBridge, ipcRenderer } = require('electron');

contextBridge.exposeInMainWorld('galinheiro', {
  endereco: ipcRenderer.sendSync('endereco'),
  pedir: (caminho) => ipcRenderer.invoke('pedir', caminho),
  conectarRede: () => ipcRenderer.invoke('conectar-rede'),
  abrirRedes: () => ipcRenderer.invoke('abrir-redes'),
});
