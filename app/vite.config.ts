import react from '@vitejs/plugin-react';
import { defineConfig } from 'vitest/config';

// Modos de build:
//   esp   -> painel servido pelo ESP32 (base "/", nomes curtos para o LittleFS)
//   pages -> demonstração no GitHub Pages (base "/<repositório>/")
// No "npm run dev", defina ESP=http://192.168.4.1 para usar o aparelho real.
const curto = (nome: string) =>
  nome.replace(/\.[a-z]+$/i, '').replace(/[^a-z0-9]/gi, '').slice(0, 7).toLowerCase() || 'a';

export default defineConfig(({ mode }) => {
  const pages = mode === 'pages';
  const desktop = mode === 'desktop';
  const esp = process.env.ESP;

  return {
    plugins: [react()],
    base: pages ? `/${process.env.REPO ?? 'avicontrol'}/` : desktop ? './' : '/',
    define: pages ? { 'import.meta.env.VITE_DEMO': JSON.stringify('1') } : undefined,
    build: {
      outDir: pages ? 'dist-pages' : desktop ? '../desktop/tela' : 'dist',
      emptyOutDir: true,
      modulePreload: { polyfill: false },
      reportCompressedSize: false,
      // Um pacote só, de propósito; o limite real (400 KB em .gz) é conferido
      // por scripts/empacotar-esp.mjs
      chunkSizeWarningLimit: 1200,
      rollupOptions: {
        ...(desktop ? { input: 'desktop.html' } : {}),
        output: {
          // LittleFS limita o caminho a 31 caracteres. Nome cortado em 7 letras:
          // "/assets/" (8) + 7 + "-" + hash (8) + ".css.gz" (7) = 31
          entryFileNames: (c) => `assets/${curto(c.name)}-[hash:8].js`,
          chunkFileNames: (c) => `assets/${curto(c.name)}-[hash:8].js`,
          assetFileNames: (a) => `assets/${curto(a.names?.[0] ?? 'a')}-[hash:8].[ext]`,
        },
      },
    },
    server: esp
      ? {
          proxy: Object.fromEntries(
            ['/api', '/modo', '/saida', '/fase', '/hora', '/simples'].map((r) => [r, esp]),
          ),
        }
      : undefined,
    test: {
      include: ['src/**/*.test.ts'],
    },
  };
});
