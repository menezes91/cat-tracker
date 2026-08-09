'use client';

import type { DeviceState } from '@/lib/types';
import { relativeTime, isStale } from '@/lib/format';

const R = 26;
const C = 2 * Math.PI * R;

function BatteryRing({ pct }: { pct: number | null }) {
  const known = pct !== null && pct >= 0;
  const value = known ? Math.max(0, Math.min(100, pct)) : 0;
  return (
    <div className="batt">
      <svg width="62" height="62" viewBox="0 0 62 62">
        <circle className="batt-track" cx="31" cy="31" r={R} fill="none" strokeWidth="5" />
        <circle
          className="batt-fill"
          cx="31" cy="31" r={R}
          fill="none"
          strokeWidth="5"
          strokeLinecap="round"
          strokeDasharray={C}
          strokeDashoffset={C * (1 - value / 100)}
          data-low={known && value <= 20}
        />
      </svg>
      <div className="batt-label">
        {known ? <>{Math.round(value)}<small>%</small></> : <small>sem ADC</small>}
      </div>
    </div>
  );
}

export default function StatusCard({ device }: { device: DeviceState }) {
  const stale = isStale(device.lastSeen);
  const tone = stale ? 'stale' : device.home ? 'home' : 'away';
  const label = stale ? 'sem contacto' : device.home ? 'em casa' : 'lá fora';

  const title = stale
    ? 'Sem sinal'
    : device.home
      ? 'Está em casa'
      : 'Anda por aí';

  const sub = stale
    ? `O dispositivo não fala connosco desde ${relativeTime(device.lastSeen)}. A última posição conhecida pode já não valer nada.`
    : device.lastFixAt
      ? `Visto ${relativeTime(device.lastSeen)} · última posição ${relativeTime(device.lastFixAt)}`
      : `Visto ${relativeTime(device.lastSeen)} · ainda sem posição GPS`;

  return (
    <section className="card status">
      <div className="status-main">
        <span className="status-badge" data-tone={tone}>
          <span className="pip" />
          {label}
        </span>
        <h1 className="status-title">{device.name ?? title}</h1>
        <p className="status-sub">{sub}</p>
      </div>
      <BatteryRing pct={device.batt} />
    </section>
  );
}
