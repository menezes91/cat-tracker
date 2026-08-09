import { NextRequest, NextResponse } from 'next/server';
import { db } from '@/lib/db';

export const dynamic = 'force-dynamic';

const MAX_POINTS = 5000;

// GET /api/history?device=xyz&from=<epoch>&to=<epoch>
// As fronteiras do dia são calculadas no cliente, que é quem sabe o fuso.
export async function GET(req: NextRequest) {
  const p = req.nextUrl.searchParams;
  const device = p.get('device');
  if (!device) return NextResponse.json({ error: 'device em falta' }, { status: 400 });

  const now = Math.floor(Date.now() / 1000);
  const from = Number(p.get('from') ?? now - 86_400);
  const to = Number(p.get('to') ?? now);
  if (!Number.isFinite(from) || !Number.isFinite(to)) {
    return NextResponse.json({ error: 'from/to inválidos' }, { status: 400 });
  }

  const sql = db();
  const rows = await sql`
    select epoch, lat, lon, hdop, sats, batt
    from fixes
    where device_id = ${device}
      and epoch >= ${Math.trunc(from)}
      and epoch <= ${Math.trunc(to)}
    order by epoch asc
    limit ${MAX_POINTS}
  `;

  return NextResponse.json({
    points: rows.map((r) => ({
      epoch: Number(r.epoch),
      lat: Number(r.lat),
      lon: Number(r.lon),
      hdop: r.hdop === null ? null : Number(r.hdop),
      sats: r.sats === null ? null : Number(r.sats),
      batt: r.batt === null ? null : Number(r.batt),
    })),
  });
}
