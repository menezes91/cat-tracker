'use client';

import { useCallback, useEffect, useMemo, useState } from 'react';
import dynamic from 'next/dynamic';
import StatusCard from './StatusCard';
import type { DeviceState, TrackPoint } from '@/lib/types';
import { APP_NAME } from '@/lib/config';
import {
  dayBounds, dayLabel, formatDistance, haversine, isStale, relativeTime,
} from '@/lib/format';

// maplibre precisa de DOM — nada de SSR
const MapView = dynamic(() => import('./MapView'), {
  ssr: false,
  loading: () => <div className="map-root skeleton" />,
});

const POLL_MS = 30_000;
const DAYS = [0, 1, 2, 3, 4, 5, 6];

export default function Dashboard() {
  const [device, setDevice] = useState<DeviceState | null>(null);
  const [points, setPoints] = useState<TrackPoint[]>([]);
  const [day, setDay] = useState(0);
  const [loaded, setLoaded] = useState(false);

  const loadState = useCallback(async () => {
    try {
      const r = await fetch('/api/state', { cache: 'no-store' });
      const j = await r.json();
      setDevice(j.device ?? null);
    } catch {
      /* rede foi-se; mantém o que está no ecrã */
    } finally {
      setLoaded(true);
    }
  }, []);

  const loadHistory = useCallback(async (deviceId: string, offset: number) => {
    const { from, to } = dayBounds(offset);
    try {
      const r = await fetch(
        `/api/history?device=${encodeURIComponent(deviceId)}&from=${from}&to=${to}`,
        { cache: 'no-store' }
      );
      const j = await r.json();
      setPoints(j.points ?? []);
    } catch {
      setPoints([]);
    }
  }, []);

  useEffect(() => {
    loadState();
    const t = setInterval(loadState, POLL_MS);
    return () => clearInterval(t);
  }, [loadState]);

  // O histórico segue o mesmo ritmo do estado, para o rasto ir crescendo.
  const deviceId = device?.deviceId;
  useEffect(() => {
    if (!deviceId) return;
    loadHistory(deviceId, day);
    const t = setInterval(() => loadHistory(deviceId, day), POLL_MS);
    return () => clearInterval(t);
  }, [deviceId, day, loadHistory]);

  const stats = useMemo(() => {
    let dist = 0;
    for (let i = 1; i < points.length; i++) dist += haversine(points[i - 1], points[i]);
    const span =
      points.length > 1
        ? (points[points.length - 1].epoch - points[0].epoch) / 3600
        : 0;
    return { dist, count: points.length, span };
  }, [points]);

  const current =
    device?.lat != null && device?.lon != null
      ? { lat: device.lat, lon: device.lon }
      : points.length > 0
        ? { lat: points[points.length - 1].lat, lon: points[points.length - 1].lon }
        : null;

  return (
    <main className="shell">
      <header className="header">
        <div className="brand">
          <span className="brand-mark" aria-hidden>🐾</span>
          {APP_NAME}
        </div>
        {device && (
          <div className="live">
            <span className="live-dot" />
            {relativeTime(device.lastSeen)}
          </div>
        )}
      </header>

      {!loaded ? (
        <>
          <div className="skeleton" style={{ height: 128 }} />
          <div className="skeleton" style={{ height: 340 }} />
        </>
      ) : !device ? (
        <section className="card empty">
          <strong>Ainda não chegou nada</strong>
          Assim que o tracker fizer o primeiro upload, aparece aqui.
          <br />
          Confirma que o <code>INGEST_URL</code> no <code>secrets.h</code> aponta para esta app.
        </section>
      ) : (
        <>
          <StatusCard device={device} />

          <section className="card map-card">
            <MapView
              points={points}
              current={current}
              stale={isStale(device.lastSeen)}
              fitKey={`${device.deviceId}:${day}`}
            />
            {points.length === 0 && (
              <div className="map-empty">
                <strong>Sem percurso {day === 0 ? 'hoje' : 'neste dia'}</strong>
                O GPS só liga quando o gato se mexe fora de casa.
              </div>
            )}
          </section>

          <div className="days">
            {DAYS.map((d) => (
              <button
                key={d}
                className="day"
                aria-pressed={d === day}
                onClick={() => setDay(d)}
              >
                {dayLabel(d)}
              </button>
            ))}
          </div>

          <section className="stats">
            <div className="stat">
              <div className="stat-value">{formatDistance(stats.dist)}</div>
              <div className="stat-label">percorrido</div>
            </div>
            <div className="stat">
              <div className="stat-value">{stats.count}</div>
              <div className="stat-label">posições</div>
            </div>
            <div className="stat">
              <div className="stat-value">
                {stats.span >= 1 ? `${stats.span.toFixed(0)} h` : '—'}
              </div>
              <div className="stat-label">de actividade</div>
            </div>
          </section>

          <p className="footnote">
            {device.deviceId} · actualiza a cada {POLL_MS / 1000} s
          </p>
        </>
      )}
    </main>
  );
}
