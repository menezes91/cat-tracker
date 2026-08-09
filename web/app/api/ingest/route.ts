import { NextRequest, NextResponse } from 'next/server';
import { db } from '@/lib/db';

export const dynamic = 'force-dynamic';

const MAX_FIXES = 500;
const EPOCH_MIN = 946_684_800; // 2000-01-01 — abaixo disto é lixo do GPS

type InFix = {
  lat: number;
  lon: number;
  epoch: number;
  hdop?: number | null;
  sats?: number | null;
  batt?: number | null;
};

function bad(msg: string, status = 400) {
  return NextResponse.json({ ok: false, error: msg }, { status });
}

function numOrNull(v: unknown): number | null {
  return typeof v === 'number' && Number.isFinite(v) ? v : null;
}

export async function POST(req: NextRequest) {
  let body: Record<string, unknown>;
  try {
    body = await req.json();
  } catch {
    return bad('corpo não é JSON válido');
  }

  const device = String(body.device ?? '').trim();
  if (!device || device.length > 64) return bad('campo "device" em falta ou inválido');

  const home = typeof body.home === 'boolean' ? body.home : null;
  const batt = numOrNull(body.batt);

  const raw = Array.isArray(body.fixes) ? (body.fixes as InFix[]) : [];
  if (raw.length > MAX_FIXES) return bad(`no máximo ${MAX_FIXES} fixes por pedido`);

  // Um fix com coordenadas impossíveis ou data pré-2000 é ruído do GPS,
  // não vale a pena guardar — mas também não é motivo para rejeitar o lote.
  const horizon = Math.floor(Date.now() / 1000) + 86_400;
  const fixes = raw.filter(
    (f) =>
      f &&
      Number.isFinite(f.lat) && Math.abs(f.lat) <= 90 &&
      Number.isFinite(f.lon) && Math.abs(f.lon) <= 180 &&
      Number.isFinite(f.epoch) && f.epoch > EPOCH_MIN && f.epoch < horizon
  );

  const sql = db();

  if (fixes.length > 0) {
    await sql`
      insert into fixes (device_id, epoch, lat, lon, hdop, sats, batt)
      select ${device}, t.epoch, t.lat, t.lon, t.hdop, t.sats, t.batt
      from unnest(
        ${fixes.map((f) => Math.trunc(f.epoch))}::bigint[],
        ${fixes.map((f) => f.lat)}::double precision[],
        ${fixes.map((f) => f.lon)}::double precision[],
        ${fixes.map((f) => numOrNull(f.hdop))}::real[],
        ${fixes.map((f) => numOrNull(f.sats))}::smallint[],
        ${fixes.map((f) => numOrNull(f.batt))}::smallint[]
      ) as t(epoch, lat, lon, hdop, sats, batt)
      on conflict (device_id, epoch) do nothing
    `;
  }

  // O fix mais recente deste lote — pode não ser o último do array se o
  // dispositivo reenviar histórico fora de ordem.
  const newest = fixes.reduce<InFix | null>(
    (best, f) => (!best || f.epoch > best.epoch ? f : best),
    null
  );
  const newestAt = newest ? new Date(newest.epoch * 1000).toISOString() : null;

  await sql`
    insert into devices (device_id, home, batt, last_seen, last_fix_at, last_lat, last_lon)
    values (
      ${device}, ${home}, ${batt}, now(),
      ${newestAt}::timestamptz, ${newest?.lat ?? null}, ${newest?.lon ?? null}
    )
    on conflict (device_id) do update set
      home        = coalesce(excluded.home, devices.home),
      batt        = coalesce(excluded.batt, devices.batt),
      last_seen   = excluded.last_seen,
      -- só avança a posição se o lote trouxer mesmo algo mais recente
      last_fix_at = case
                      when excluded.last_fix_at is not null
                       and (devices.last_fix_at is null
                            or excluded.last_fix_at > devices.last_fix_at)
                      then excluded.last_fix_at else devices.last_fix_at end,
      last_lat    = case
                      when excluded.last_fix_at is not null
                       and (devices.last_fix_at is null
                            or excluded.last_fix_at > devices.last_fix_at)
                      then excluded.last_lat else devices.last_lat end,
      last_lon    = case
                      when excluded.last_fix_at is not null
                       and (devices.last_fix_at is null
                            or excluded.last_fix_at > devices.last_fix_at)
                      then excluded.last_lon else devices.last_lon end,
      updated_at  = now()
  `;

  return NextResponse.json({
    ok: true,
    accepted: fixes.length,
    discarded: raw.length - fixes.length,
    server_time: Math.floor(Date.now() / 1000),
  });
}
