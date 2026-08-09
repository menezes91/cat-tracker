import { NextResponse } from 'next/server';
import { db } from '@/lib/db';

export const dynamic = 'force-dynamic';

// GET /api/health — diz se a app está de pé, se chega à base de dados e
// se as tabelas existem. Serve para separar "o deploy falhou" de "o
// deploy está bom mas a base de dados não está pronta".
export async function GET() {
  if (!process.env.DATABASE_URL) {
    return NextResponse.json(
      { ok: false, app: 'ok', database: 'DATABASE_URL não está definida' },
      { status: 503 }
    );
  }

  try {
    const sql = db();
    const rows = await sql`
      select to_regclass('public.devices') as devices,
             to_regclass('public.fixes')   as fixes
    `;
    const ready = Boolean(rows[0]?.devices && rows[0]?.fixes);
    return NextResponse.json(
      {
        ok: ready,
        app: 'ok',
        database: 'ligada',
        tables: ready ? 'ok' : 'em falta — corre `npm run db:setup`',
      },
      { status: ready ? 200 : 503 }
    );
  } catch (e) {
    return NextResponse.json(
      {
        ok: false,
        app: 'ok',
        database: 'erro a ligar',
        detail: (e instanceof Error ? e.message : String(e)).slice(0, 200),
      },
      { status: 503 }
    );
  }
}
