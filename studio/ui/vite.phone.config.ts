import { defineConfig } from 'vite';
import { svelte } from '@sveltejs/vite-plugin-svelte';

// The phone and tablet screens (src/phone/), built for the iOS and Android shells to bundle.
export default defineConfig({
  plugins: [svelte()],
  base: './',
  build: {
    outDir: 'dist-phone',
    emptyOutDir: true,
    target: 'es2022',
    rollupOptions: { input: ['phone.html', 'index.html'] },     // index.html: Studio itself, for Configuration
  },
  server: { port: 5174, strictPort: true, host: '127.0.0.1' },
});
