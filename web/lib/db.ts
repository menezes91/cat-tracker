import { neon, type NeonQueryFunction } from '@neondatabase/serverless';

let cached: NeonQueryFunction<false, false> | null = null;

// Lazy de propósito: se isto corresse ao importar o módulo, o `next build`
// rebentava sem DATABASE_URL definida. Assim só falha em runtime, no pedido.
export function db(): NeonQueryFunction<false, false> {
  if (!cached) {
    const url = process.env.DATABASE_URL;
    if (!url) {
      throw new Error(
        'DATABASE_URL em falta. Copia o .env.example para .env.local e mete a ' +
        'connection string do Neon (ou define a variável no painel da Vercel).'
      );
    }
    cached = neon(url);
  }
  return cached;
}
