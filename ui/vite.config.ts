import { defineConfig } from 'vite';

// Todo el resultado va plano en dist/ (sin subcarpetas): el plugin sirve cada archivo por su nombre desde BinaryData.
export default defineConfig({
  base: './',
  build: {
    outDir: 'dist',
    emptyOutDir: true,
    assetsDir: '',
    assetsInlineLimit: 0,
    modulePreload: false,
    target: 'es2020',
    rollupOptions: {
      output: {
        entryFileNames: 'app.js',
        chunkFileNames: '[name].js',
        assetFileNames: '[name][extname]'
      }
    }
  },
  server: { port: 5173, fs: { allow: ['..'] } }
});
