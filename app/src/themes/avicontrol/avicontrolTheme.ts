// Tema do painel: parte do "neutral" do Astryx e muda só tokens.
// Depois de editar, rode: npm run tema   (npx @astryxdesign/cli theme build ...)

import { defineTheme } from '@astryxdesign/core/theme';
// Parte do tema neutral já compilado: no navegador não roda o defineTheme
import { neutralTheme } from '@astryxdesign/theme-neutral/built';

// Fonte do sistema: o painel roda sem internet e o LittleFS é pequeno.
const SISTEMA =
  'system-ui, -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, Helvetica, Arial, sans-serif';

export const avicontrolTheme = defineTheme({
  name: 'avicontrol',
  extends: neutralTheme,

  typography: {
    body: { family: 'system-ui', fallbacks: SISTEMA },
    heading: { family: 'system-ui', fallbacks: SISTEMA },
    code: {
      family: 'ui-monospace',
      fallbacks: '"SF Mono", Consolas, "Liberation Mono", monospace',
    },
  },

  adaptations: {
    // Barra lateral a partir de 900 px (AppShell usa o ponto "md")
    widthBreakpoints: { md: 900 },
    rules: [
      // Toque: controles com pelo menos 44 px de altura
      {
        when: { pointer: 'coarse' },
        value: {
          tokens: {
            '--size-element-md': '44px',
            '--size-element-lg': '48px',
          },
        },
      },
    ],
  },

  // Transições curtas de estado
  motion: { fast: 100, medium: 150, slow: 300, ratio: 0.75 },

  tokens: {
    // Um só tom de destaque: verde escuro (claro / escuro)
    '--color-accent': ['#1f5f3f', '#7cc29c'],
    '--color-accent-muted': ['#1f5f3f26', '#7cc29c33'],
    '--color-on-accent': ['#ffffff', '#0c1f15'],
    '--color-text-accent': ['#1f5f3f', '#8fd0ad'],
    '--color-icon-accent': ['#1f5f3f', '#8fd0ad'],

    // Atenção: âmbar
    '--color-warning': ['#b56a00', '#e0a040'],
    '--color-on-warning': ['#ffffff', '#1f1300'],
    '--color-warning-muted': ['#f6e7cf', '#e0a04029'],
    '--color-text-warning': ['#8a4f00', '#f0bd6e'],
    '--color-on-warning-muted': ['#6b3d00', '#f0bd6e'],

    // Alarme e falha: vermelho
    '--color-error': ['#b3261e', '#ff7a6e'],
    '--color-on-error': ['#ffffff', '#2a0805'],
    '--color-error-muted': ['#f8e1df', '#ff7a6e29'],
    '--color-text-error': ['#9c1f18', '#ff9a90'],
    '--color-on-error-muted': ['#7c1711', '#ffb0a8'],

    // Informação: azul acinzentado
    '--color-info': ['#46677d', '#93b3c8'],
    '--color-on-info': ['#ffffff', '#0d1a22'],
    '--color-info-muted': ['#e3eaef', '#93b3c829'],
    '--color-text-info': ['#36566b', '#a9c5d8'],
    '--color-on-info-muted': ['#2c4859', '#b5cfe0'],

    // Cantos discretos
    '--radius-inner': '3px',
    '--radius-element': '5px',
    '--radius-container': '8px',
    '--radius-page': '10px',
  },

  // Cores próprias do painel, usadas só para indicar as lâmpadas
  localTokens: {
    '--av-luz-quente': ['#b86e12', '#d9923a'],
    '--av-luz-fria': ['#4b7896', '#7ea6c3'],
    '--av-escuro': ['#d9dcdf', '#3a3d41'],
  },
});
