import { StrictMode } from 'react';
import { createRoot } from 'react-dom/client';
import '@astryxdesign/core/reset.css';
import '@astryxdesign/core/astryx.css';
import '../astryx-themes';
import '../tema.css';
import './desktop.css';
import { T } from '../textos';
import { AppWindows } from './AppWindows';

// No computador, a hora de referência é a do Windows
Object.assign(T, {
  horaCelular: 'Hora do computador',
  usarHoraCelular: 'Usar a hora do computador',
  semContatoDetalhe:
    'Tentando de novo a cada 2 s. Confira se o computador está na rede Galinheiro-TCC.',
});

createRoot(document.getElementById('root')!).render(
  <StrictMode>
    <AppWindows />
  </StrictMode>,
);
