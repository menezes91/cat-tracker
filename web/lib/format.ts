const rtf = new Intl.RelativeTimeFormat('pt-PT', { numeric: 'auto' });

export function relativeTime(iso: string | null): string {
  if (!iso) return 'sem dados';
  const secs = Math.round((Date.parse(iso) - Date.now()) / 1000);
  const abs = Math.abs(secs);
  if (abs < 45) return 'agora mesmo';
  if (abs < 3600) return rtf.format(Math.round(secs / 60), 'minute');
  if (abs < 86_400) return rtf.format(Math.round(secs / 3600), 'hour');
  return rtf.format(Math.round(secs / 86_400), 'day');
}

export function isStale(iso: string | null, maxAgeMin = 45): boolean {
  if (!iso) return true;
  return Date.now() - Date.parse(iso) > maxAgeMin * 60_000;
}

/** Distância em metros entre dois pontos (haversine). */
export function haversine(
  a: { lat: number; lon: number },
  b: { lat: number; lon: number }
): number {
  const R = 6_371_000;
  const toRad = (d: number) => (d * Math.PI) / 180;
  const dLat = toRad(b.lat - a.lat);
  const dLon = toRad(b.lon - a.lon);
  const s =
    Math.sin(dLat / 2) ** 2 +
    Math.cos(toRad(a.lat)) * Math.cos(toRad(b.lat)) * Math.sin(dLon / 2) ** 2;
  return 2 * R * Math.asin(Math.sqrt(s));
}

export function formatDistance(m: number): string {
  if (m < 1000) return `${Math.round(m)} m`;
  return `${(m / 1000).toFixed(m < 10_000 ? 1 : 0)} km`;
}

/** Início e fim (epoch, segundos) de um dia local, com offset em dias. */
export function dayBounds(offsetDays: number): { from: number; to: number } {
  const d = new Date();
  d.setDate(d.getDate() - offsetDays);
  d.setHours(0, 0, 0, 0);
  const from = Math.floor(d.getTime() / 1000);
  return { from, to: from + 86_400 - 1 };
}

export function dayLabel(offsetDays: number): string {
  if (offsetDays === 0) return 'Hoje';
  if (offsetDays === 1) return 'Ontem';
  const d = new Date();
  d.setDate(d.getDate() - offsetDays);
  return d.toLocaleDateString('pt-PT', { weekday: 'short', day: 'numeric' });
}
