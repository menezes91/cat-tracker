// ============================================================
// config.h — TODOS os pinos e parâmetros num só sítio.
// A migração para o HT-CT62 faz-se apenas neste ficheiro.
// ============================================================
#pragma once

// ---------- MODO ----------
// DEV_MODE 1: sem deep sleep, ciclo com delay, logs verbosos no USB.
// DEV_MODE 0: deep sleep real com wake por movimento (o USB série
//             desaparece a cada sleep — é normal).
#define DEV_MODE 1

// ---------- PINOS (ESP32-C3 SuperMini) ----------
#define PIN_GPS_RX      6    // liga ao TX do GPS
#define PIN_GPS_TX      7    // liga ao RX do GPS
#define PIN_I2C_SDA     4
#define PIN_I2C_SCL     5
#define PIN_LIS_INT1    3    // wake do deep sleep (tem de ser GPIO 0-5!)
#define PIN_BAT_ADC     1    // divisor 1M/1M (fase 2)
#define PIN_GPS_EN      0    // gate do P-MOSFET (fase 2; LOW = GPS ligado)

// Fase 2 — mete a 1 quando montares o hardware correspondente
#define HAS_GPS_EN        0
#define HAS_BATTERY_ADC   0

// ---------- WIFI / MQTT ----------
#define WIFI_SSID       "A_TUA_REDE"
#define WIFI_PASS       "A_TUA_PASS"
#define MQTT_HOST       "192.168.1.10"   // IP do Home Assistant / broker
#define MQTT_PORT       1883
#define MQTT_USER       "mqtt_user"
#define MQTT_PASSWD     "mqtt_pass"
#define DEVICE_ID       "gato_tracker"

// ---------- COMPORTAMENTO ----------
#define GPS_BAUD            9600
#define GPS_FIX_TIMEOUT_MS  90000UL   // desiste do fix ao fim disto
#define GPS_MIN_SATS        4
#define GPS_MAX_HDOP        500       // hdop*100 (5.00)

#define SLEEP_HEARTBEAT_S   1800      // wake por timer: 30 min (estado/bateria)
#define UPLOAD_EVERY_N_FIX  5         // tenta upload após N fixes guardados
#define WIFI_CONNECT_MS     12000
#define HOME_SCAN_MS        3000      // scan passivo pelo SSID de casa

// Movimento (LIS3DH @ ±2g, 10 Hz low-power)
#define MOTION_THS          0x10      // 16 × 16 mg = 256 mg
#define MOTION_DUR          0x01      // 1 × 100 ms

#define LOG_FILE            "/fixes.bin"
#define LOG_MAX_BYTES       32768     // ~2300 fixes; roda quando encher
