const { contextBridge, ipcRenderer } = require('electron');

contextBridge.exposeInMainWorld('galinheiro', {
  endereco: ipcRenderer.sendSync('endereco'),
  pedir: (caminho) => ipcRenderer.invoke('pedir', caminho),
  pedirBruto: (caminho) => ipcRenderer.invoke('pedir-bruto', caminho),
  conectarRede: () => ipcRenderer.invoke('conectar-rede'),
  abrirRedes: () => ipcRenderer.invoke('abrir-redes'),
});
