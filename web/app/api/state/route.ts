import { NextRequest, NextResponse } from 'next/server';
import { db } from '@/lib/db';

export const dynamic = 'force-dynamic';

// GET /api/state            → o dispositivo que falou connosco mais recentemente
// GET /api/state?device=xyz → esse em concreto
export async function GET(req: NextRequest) {
  const device = req.nextUrl.searchParams.get('device');
  const sql = db();

  const rows = device
    ? await sql`
        select device_id, name, home, batt, last_seen, last_fix_at, last_lat, last_lon
        from devices where device_id = ${device} limit 1
      `
    : await sql`
        select device_id, name, home, batt, last_seen, last_fix_at, last_lat, last_lon
        from devices order by last_seen desc nulls last limit 1
      `;

  if (rows.length === 0) {
    return NextResponse.json({ device: null });
  }

  const r = rows[0];
  return NextResponse.json({
    device: {
      deviceId: r.device_id as string,
      name: (r.name as string | null) ?? null,
      home: (r.home as boolean | null) ?? null,
      batt: (r.batt as number | null) ?? null,
      lastSeen: r.last_seen ? new Date(r.last_seen as string).toISOString() : null,
      lastFixAt: r.last_fix_at ? new Date(r.last_fix_at as string).toISOString() : null,
      lat: (r.last_lat as number | null) ?? null,
      lon: (r.last_lon as number | null) ?? null,
    },
  });
}
