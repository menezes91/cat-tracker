-- ============================================================
-- Schema do Cat Tracker (Neon / Postgres)
-- Corre com:  npm run db:setup
-- É idempotente — podes correr as vezes que quiseres.
-- ============================================================

-- Histórico de posições.
-- A chave primária (device_id, epoch) dá idempotência de graça: se o
-- dispositivo reenviar o mesmo lote porque perdeu a resposta, não
-- duplica nada.
create table if not exists fixes (
  device_id  text             not null,
  epoch      bigint           not null,   -- segundos UTC, vindos do GPS
  lat        double precision not null,
  lon        double precision not null,
  hdop       real,
  sats       smallint,
  batt       smallint,                    -- null = sem leitura (fase 2)
  created_at timestamptz      not null default now(),
  primary key (device_id, epoch)
);

create index if not exists fixes_device_epoch_idx
  on fixes (device_id, epoch desc);

-- Estado actual, uma linha por dispositivo.
-- last_seen  = quando o dispositivo falou connosco pela última vez
-- last_fix_at = data do fix mais recente que temos
-- Os dois são diferentes de propósito: o gato pode estar em casa a
-- reportar de 30 em 30 min sem nunca ligar o GPS.
create table if not exists devices (
  device_id   text primary key,
  name        text,
  home        boolean,
  batt        smallint,
  last_seen   timestamptz,
  last_fix_at timestamptz,
  last_lat    double precision,
  last_lon    double precision,
  updated_at  timestamptz not null default now()
);
