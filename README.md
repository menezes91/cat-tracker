# Cat Tracker

Tracker GPS para gato, em duas metades:

```
/                ESP32-C3 · firmware Arduino
/web             Next.js · PWA + API, para a Vercel
```

O dispositivo acumula fixes na flash e, quando volta a ver o WiFi de casa,
faz um `POST` do lote para `/api/ingest`. A app lê da mesma base de dados
e mostra estado e percurso.

```
ESP32-C3  ──HTTPS POST──>  /api/ingest (Vercel)  ──>  Postgres (Neon)
                                                        │
PWA  <───────────────────────────────────────────────────
```

---

## Firmware

### Setup no Arduino IDE

1. **Board:** ESP32C3 Dev Module (core ESP32 da Espressif, v3.x)
2. **Tools → USB CDC On Boot: Enabled** ← sem isto não há monitor série no SuperMini
3. Bibliotecas (Library Manager): **TinyGPSPlus** (Mikal Hart)
4. Copia `secrets.example.h` para `secrets.h` e preenche SSID, password e `INGEST_URL`
5. Abre `cat_tracker.ino` (a pasta tem de se chamar `cat_tracker`)

O `secrets.h` está no `.gitignore` — as credenciais nunca vão para o repositório.

### Sequência de testes

| # | O quê | Esperado |
|---|---|---|
| 1 | Upload com tudo ligado, monitor a 115200 | banner `=== CAT TRACKER (DEV) ===` |
| 2 | Accel | sem aviso `[accel]` — se aparecer: CS→3V3? SDO→GND? |
| 3 | GPS à janela/rua | `[gps] FIX ...` com coordenadas |
| 4 | WiFi | `[home] SIM` |
| 5 | Upload | `[net] aceite, log limpo` e o gato aparece na app |
| 6 | Movimento | abana a placa → próximo ciclo mostra `motion=1` |

### Estrutura

```
config.h         pinos e parâmetros — MIGRAÇÃO PARA HT-CT62 SÓ MEXE AQUI
secrets.h        credenciais (não versionado)
fix.h            struct Fix (16 bytes, packed) — partilhada por tudo
lis3dh.h         driver por registos: low-power 10 Hz + interrupt INT1
gps_module.h     TinyGPS++ / fix com timeout / LUT de bateria
storage.h        log binário em LittleFS com rotação
transport.h      interface semântica + WiFi/HTTPS
cat_tracker.ino  máquina de estados
```

### DEV_MODE

`config.h` arranca com `DEV_MODE 1`: sem deep sleep (ciclo completo a cada
60 s) e logs verbosos. Para o modo real, `DEV_MODE 0` — mas atenção: **em
deep sleep o USB série morre a cada ciclo**; é normal a porta COM
desaparecer e voltar. Para reprogramar em modo real: mantém BOOT premido,
toca em RST, larga BOOT, e faz upload.

### O que é enviado

Um `POST` por ciclo, em lotes de até 60 fixes:

```json
{
  "device": "gato",
  "home": true,
  "batt": 87,
  "fixes": [
    { "lat": 38.7223456, "lon": -9.1393210, "epoch": 1754745600,
      "hdop": 1.20, "sats": 9, "batt": 87 }
  ]
}
```

O log local só é limpo depois de o servidor responder `2xx`. Se a resposta
se perder e o lote for reenviado, a chave primária `(device_id, epoch)`
trata dos duplicados.

### Fase 2 (quando o hardware chegar)

Em `config.h`:
- `HAS_GPS_EN 1` depois de montar o P-MOSFET no GPIO0
- `HAS_BATTERY_ADC 1` depois de montar o divisor 1M/1M no GPIO1
- `DEV_MODE 0` para o deep sleep real

### Migração para o HT-CT62

Mesmo chip (ESP32-C3), portanto: ajustar os `#define` de pinos no
`config.h`, e acrescentar `LoRaTransport : Transport` em `transport.h`
com RadioLib. O resto não mexe.

---

## Web

### Local

```bash
cd web && npm install
```

Cria a base de dados no [Neon](https://neon.tech), copia a connection
string (a **pooled**) para `web/.env.local` a partir do `.env.example`, e:

```bash
npm run db:setup
npm run dev
```

### Vercel

1. Importa o repositório
2. **Root Directory: `web`** ← o resto fica no sítio sozinho
3. Environment Variables: `DATABASE_URL` com a connection string do Neon
4. Deploy, e mete o URL resultante no `INGEST_URL` do `secrets.h`

### API

| Rota | O quê |
|---|---|
| `POST /api/ingest` | recebe o lote do dispositivo |
| `GET /api/state` | estado actual (sem `?device=` devolve o mais recente) |
| `GET /api/history?device=&from=&to=` | fixes num intervalo (epoch) |

### Notas

- **Não há autenticação.** O `/api/ingest` aceita qualquer POST bem
  formado. Está assim de propósito para arrancar; é a primeira coisa a
  fechar antes de isto andar na rua a sério.
- O mapa usa basemaps da CARTO — sem token, sem conta.
- Os ícones são SVG. Para o ecrã principal do iOS ficar impecável convém
  acrescentar PNGs 180/192/512.
