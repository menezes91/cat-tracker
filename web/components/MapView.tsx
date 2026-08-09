'use client';

import { useEffect, useRef } from 'react';
import maplibregl from 'maplibre-gl';
import 'maplibre-gl/dist/maplibre-gl.css';
import type { TrackPoint } from '@/lib/types';

const STYLE_LIGHT = 'https://basemaps.cartocdn.com/gl/positron-gl-style/style.json';
const STYLE_DARK = 'https://basemaps.cartocdn.com/gl/dark-matter-gl-style/style.json';

function cssVar(name: string, fallback: string): string {
  if (typeof window === 'undefined') return fallback;
  const v = getComputedStyle(document.documentElement).getPropertyValue(name).trim();
  return v || fallback;
}

function rgba(hex: string, alpha: number): string {
  const h = hex.replace('#', '');
  const n = parseInt(h.length === 3 ? h.split('').map((c) => c + c).join('') : h, 16);
  return `rgba(${(n >> 16) & 255}, ${(n >> 8) & 255}, ${n & 255}, ${alpha})`;
}

type Props = {
  points: TrackPoint[];
  current: { lat: number; lon: number } | null;
  stale: boolean;
  /** Muda quando o utilizador troca de gato ou de dia — só aí reenquadramos. */
  fitKey: string;
};

export default function MapView({ points, current, stale, fitKey }: Props) {
  const boxRef = useRef<HTMLDivElement>(null);
  const mapRef = useRef<maplibregl.Map | null>(null);
  const markerRef = useRef<maplibregl.Marker | null>(null);
  const readyRef = useRef(false);
  const fittedRef = useRef(false);

  // Guardado num ref para o listener de 'style.load' ver sempre a versão
  // mais recente das props sem ter de recriar o mapa.
  const syncRef = useRef<() => void>(() => {});
  syncRef.current = () => {
    const map = mapRef.current;
    if (!map || !readyRef.current) return;

    const accent = cssVar('--sage', '#7d9b76');
    const line: [number, number][] = points.map((p) => [p.lon, p.lat]);

    // rasto — a opacidade cresce ao longo do percurso, o fim é o agora
    const trail = {
      type: 'Feature' as const,
      properties: {},
      geometry: { type: 'LineString' as const, coordinates: line.length > 1 ? line : [] },
    };
    const existing = map.getSource('trail') as maplibregl.GeoJSONSource | undefined;
    if (existing) {
      existing.setData(trail);
    } else {
      map.addSource('trail', { type: 'geojson', data: trail, lineMetrics: true });
      map.addLayer({
        id: 'trail',
        type: 'line',
        source: 'trail',
        layout: { 'line-cap': 'round', 'line-join': 'round' },
        paint: {
          'line-width': 4,
          'line-gradient': [
            'interpolate', ['linear'], ['line-progress'],
            0, rgba(accent, 0.08),
            0.6, rgba(accent, 0.45),
            1, accent,
          ],
        },
      });
    }

    // os fixes em si, discretos
    const dots = {
      type: 'FeatureCollection' as const,
      features: points.map((p) => ({
        type: 'Feature' as const,
        properties: {},
        geometry: { type: 'Point' as const, coordinates: [p.lon, p.lat] },
      })),
    };
    const dotsSrc = map.getSource('dots') as maplibregl.GeoJSONSource | undefined;
    if (dotsSrc) {
      dotsSrc.setData(dots);
    } else {
      map.addSource('dots', { type: 'geojson', data: dots });
      map.addLayer({
        id: 'dots',
        type: 'circle',
        source: 'dots',
        paint: {
          'circle-radius': 3,
          'circle-color': accent,
          'circle-opacity': 0.5,
          'circle-stroke-width': 1.5,
          'circle-stroke-color': cssVar('--surface', '#fff'),
          'circle-stroke-opacity': 0.7,
        },
      });
    }

    // posição actual
    if (current) {
      if (!markerRef.current) {
        const el = document.createElement('div');
        el.className = 'pin';
        el.innerHTML = '<div class="pin-halo"></div><div class="pin-core"></div>';
        markerRef.current = new maplibregl.Marker({ element: el })
          .setLngLat([current.lon, current.lat])
          .addTo(map);
      } else {
        markerRef.current.setLngLat([current.lon, current.lat]);
        markerRef.current.addTo(map);
      }
      markerRef.current.getElement().dataset.stale = String(stale);
    } else {
      markerRef.current?.remove();
    }

    // enquadra uma vez por conjunto de dados, não a cada polling
    const all = [...line, ...(current ? [[current.lon, current.lat] as [number, number]] : [])];
    if (all.length > 0 && !fittedRef.current) {
      fittedRef.current = true;
      if (all.length === 1) {
        map.easeTo({ center: all[0], zoom: 16, duration: 900 });
      } else {
        const b = all.reduce(
          (acc, c) => acc.extend(c),
          new maplibregl.LngLatBounds(all[0], all[0])
        );
        map.fitBounds(b, { padding: 56, maxZoom: 17, duration: 900 });
      }
    }
  };

  useEffect(() => {
    if (!boxRef.current) return;
    const dark = window.matchMedia('(prefers-color-scheme: dark)');

    const map = new maplibregl.Map({
      container: boxRef.current,
      style: dark.matches ? STYLE_DARK : STYLE_LIGHT,
      center: [-9.1393, 38.7223],
      zoom: 11,
      attributionControl: { compact: true },
    });
    mapRef.current = map;

    // 'style.load' dispara no arranque e outra vez a cada setStyle,
    // que é exactamente quando as camadas precisam de ser repostas.
    map.on('style.load', () => {
      readyRef.current = true;
      syncRef.current();
    });

    const onScheme = (e: MediaQueryListEvent) => {
      readyRef.current = false;
      map.setStyle(e.matches ? STYLE_DARK : STYLE_LIGHT);
    };
    dark.addEventListener('change', onScheme);

    return () => {
      dark.removeEventListener('change', onScheme);
      markerRef.current?.remove();
      markerRef.current = null;
      map.remove();
      mapRef.current = null;
      readyRef.current = false;
    };
  }, []);

  // novo dia (ou novo gato) → volta a enquadrar. O polling não mexe na câmara:
  // ninguém quer o mapa a saltar de 30 em 30 segundos.
  useEffect(() => {
    fittedRef.current = false;
    syncRef.current();
  }, [fitKey]);

  useEffect(() => {
    syncRef.current();
  }, [points, current, stale]);

  return <div ref={boxRef} className="map-root" />;
}
