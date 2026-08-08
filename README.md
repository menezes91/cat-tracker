# Cat Tracker — Firmware v1 (bancada)

## Setup no Arduino IDE

1. **Board:** ESP32C3 Dev Module (core ESP32 da Espressif, v3.x)
2. **Tools → USB CDC On Boot: Enabled** ← sem isto não há monitor série no SuperMini
3. Bibliotecas (Library Manager):
   - **TinyGPSPlus** (Mikal Hart)
   - **PubSubClient** (Nick O'Leary)
4. Abre `cat_tracker.ino` (a pasta tem de se chamar `cat_tracker`)
5. Edita `config.h`: SSID, password, IP do broker MQTT

## Sequência de testes (por esta ordem)

| # | O quê | Esperado |
|---|---|---|
| 1 | Upload com tudo ligado, monitor a 115200 | banner `=== CAT TRACKER (DEV) ===` |
| 2 | Accel | sem aviso `[accel]` — se aparecer: CS→3V3? SDO→GND? |
| 3 | GPS à janela/rua | `[gps] FIX ...` com coordenadas |
| 4 | WiFi | `[home] SIM` + `[wifi] ligado` |
| 5 | MQTT | entidades `device_tracker.gato`, sensores bateria e last-seen aparecem sozinhos no HA (discovery) |
| 6 | Movimento | abana a placa → próximo ciclo mostra `motion=1` |

## Estrutura

```
config.h       pinos e parâmetros — MIGRAÇÃO PARA HT-CT62 SÓ MEXE AQUI
fix.h          struct Fix (16 bytes, packed) — partilhada por tudo
lis3dh.h       driver por registos: low-power 10 Hz + interrupt INT1
gps_module.h   TinyGPS++ / fix com timeout / LUT de bateria
storage.h      log binário em LittleFS com rotação
transport.h    interface semântica + WiFi/MQTT com HA discovery
cat_tracker.ino  máquina de estados
```

## DEV_MODE

`config.h` arranca com `DEV_MODE 1`: sem deep sleep (o ciclo repete com
delay de 30 s) e logs verbosos. Para o modo real, `DEV_MODE 0` — mas
atenção: **em deep sleep o USB série morre a cada ciclo**; é normal a
porta COM desaparecer e voltar. Para reprogramar em modo real: mantém
BOOT premido, toca em RST, larga BOOT, e faz upload.

## MQTT — o que é publicado

| Tópico | Conteúdo | Retained |
|---|---|---|
| `gato/state` | `home` / `not_home` | sim |
| `gato/attrs` | lat, lon, gps_accuracy, battery_level, sats, last_seen | sim |
| `gato/log` | histórico, 1 JSON por fix (para Influx/Node-RED) | não |
| `homeassistant/.../config` | discovery (3 entidades) | sim |

O histórico em `gato/log` **não** vai para o mapa do HA (o recorder não
aceita timestamps retroativos) — apanha-o com Node-RED ou Telegraf e
mete no InfluxDB, como falado.

## Fase 2 (quando o hardware chegar)

Em `config.h`:
- `HAS_GPS_EN 1` depois de montar o P-MOSFET no GPIO0
- `HAS_BATTERY_ADC 1` depois de montar o divisor 1M/1M no GPIO1
- `DEV_MODE 0` para o deep sleep real

## Migração para o HT-CT62

Mesmo chip (ESP32-C3), portanto: ajustar os `#define` de pinos no
`config.h`, e acrescentar `LoRaTransport : Transport` em `transport.h`
com RadioLib. O resto não mexe.
