// Cria as tabelas no Neon. Corre com: npm run db:setup
import { readFile } from 'node:fs/promises';
import { fileURLToPath } from 'node:url';
import { dirname, join } from 'node:path';
import { neon } from '@neondatabase/serverless';

const here = dirname(fileURLToPath(import.meta.url));

// carrega .env.local sem dependências
try {
  const env = await readFile(join(here, '..', '.env.local'), 'utf8');
  for (const line of env.split('\n')) {
    const m = line.match(/^\s*([A-Z_][A-Z0-9_]*)\s*=\s*(.*)\s*$/i);
    if (m && !process.env[m[1]]) {
      process.env[m[1]] = m[2].replace(/^["']|["']$/g, '');
    }
  }
} catch {
  // sem .env.local — assume que DATABASE_URL já está no ambiente
}

if (!process.env.DATABASE_URL) {
  console.error('DATABASE_URL em falta. Cria o web/.env.local a partir do .env.example.');
  process.exit(1);
}

const sql = neon(process.env.DATABASE_URL);
const schema = await readFile(join(here, '..', 'lib', 'schema.sql'), 'utf8');

// o driver HTTP do Neon corre uma instrução de cada vez
const statements = schema
  .split(';')
  .map((s) => s.replace(/^\s*--.*$/gm, '').trim())
  .filter(Boolean);

for (const stmt of statements) {
  const label = stmt.split('\n')[0].slice(0, 60);
  await sql.query(stmt);
  console.log('  ok  ' + label);
}

console.log(`\n${statements.length} instruções aplicadas.`);
