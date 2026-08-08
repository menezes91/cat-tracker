// ============================================================
// cat_tracker.ino — máquina de estados principal
//
// PROD: acordar (movimento|timer) → casa? → fix → guardar → dormir
// DEV : monitor de atividade contínuo (1 log/s com valores crus)
//       + ciclo completo (WiFi/GPS) a cada DEV_CYCLE_EVERY_S
// ============================================================
#include <Arduino.h>
#include "config.h"
#include "fix.h"
#include "lis3dh.h"
#include "gps_module.h"
#include "storage.h"
#include "transport.h"

#define DEV_CYCLE_EVERY_S 60   // em DEV: ciclo completo a cada 60 s

Lis3dh            accel;
GpsModule         gps;
FixLog            fixLog;
WifiMqttTransport wifi;

#if DEV_MODE
  #define LOG(...) do { Serial.printf(__VA_ARGS__); Serial.println(); } while (0)
#else
  #define LOG(...)
#endif

// ------------------------------------------------------------
void goToSleep() {
#if !DEV_MODE
  esp_deep_sleep_enable_gpio_wakeup(BIT(PIN_LIS_INT1), ESP_GPIO_WAKEUP_GPIO_HIGH);
  esp_sleep_enable_timer_wakeup((uint64_t)SLEEP_HEARTBEAT_S * 1000000ULL);
  esp_deep_sleep_start();
#endif
}

// ------------------------------------------------------------
void runCycle(bool motionWake) {
  uint8_t batt = readBatteryPct();
  LOG("[cycle] motion=%d batt=%d stored=%u", motionWake, batt, fixLog.count());

  bool home = wifi.isAvailable();
  LOG("[home] %s", home ? "SIM (SSID visivel)" : "nao");

  Fix f{};
  bool haveFix = false;

  if (!home && motionWake) {
    LOG("[gps] a tentar fix (timeout %lu ms)...", GPS_FIX_TIMEOUT_MS);
    haveFix = gps.getFix(f, GPS_FIX_TIMEOUT_MS);
    if (haveFix) {
      f.battPct = batt;
      fixLog.append(f);
      LOG("[gps] FIX %.7f,%.7f sats=%d hdop=%.2f (guardado, total=%u)",
          f.lat/1e7, f.lon/1e7, f.sats, f.hdop/100.0, fixLog.count());
    } else {
      LOG("[gps] sem fix dentro do timeout");
    }
  }

  bool tryUpload = home || fixLog.count() >= UPLOAD_EVERY_N_FIX;
  if (tryUpload && wifi.isAvailable() && wifi.connect()) {
    LOG("[wifi] ligado, a enviar...");
    if (haveFix) wifi.sendFix(f, home);
    else if (fixLog.count() > 0) {
      Fix last{};
      fixLog.forEach([&](const Fix &fx){ last = fx; return true; });
      wifi.sendFix(last, home);
    }
    if (fixLog.count() > 0) {
      bool ok = wifi.sendBatch(
        [&](std::function<bool(const Fix&)> cb){ return fixLog.forEach(cb); },
        fixLog.count());
      if (ok) { fixLog.clear(); LOG("[wifi] log enviado e limpo"); }
      else    LOG("[wifi] envio parcial — log mantido");
    }
    wifi.disconnect();
  }
  LOG("[cycle] fim");
}

// ------------------------------------------------------------
void setup() {
#if DEV_MODE
  Serial.begin(115200);
  delay(2000);
  LOG("\n=== CAT TRACKER (DEV) ===");
#endif

  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  pinMode(PIN_LIS_INT1, INPUT);
  gps.begin();

  if (!fixLog.begin()) LOG("[fs] ERRO LittleFS");

  int rc = accel.begin(MOTION_THS, MOTION_DUR);
  if (rc == 2) { LOG("[accel] LIS3DSH (0x3F) — driver incompativel! Parado."); while (1) delay(1000); }
  if (rc != 0) LOG("[accel] AVISO: nao encontrado (rc=%d) — CS a 3V3? SDO a GND?", rc);

#if DEV_MODE
  LOG("[dev] monitor de atividade: 1 log/s · ciclo completo a cada %d s", DEV_CYCLE_EVERY_S);
#else
  auto cause = esp_sleep_get_wakeup_cause();
  bool motionWake = (cause == ESP_SLEEP_WAKEUP_GPIO) || (cause == ESP_SLEEP_WAKEUP_UNDEFINED);
  if (cause == ESP_SLEEP_WAKEUP_GPIO) accel.clearInt();
  runCycle(motionWake);
  goToSleep();
#endif
}

// ------------------------------------------------------------
#if DEV_MODE
static const char* activityLabel(float dev) {
  if (dev < 30)   return "gato parado (ou a julgar-te)";
  if (dev < 80)   return "a espreguicar / lambidelas";
  if (dev < 250)  return "a andar";
  if (dev < 600)  return "a correr";
  return          ">>> ZOOMIES <<<";
}
#endif

void loop() {
#if DEV_MODE
  static uint32_t secs = 0;
  static bool motionInWindow = false;

  // 1 s de amostras a ~10 Hz
  float x = 0, y = 0, z = 0, sum = 0;
  int n = 0;
  bool int1 = false;
  for (int i = 0; i < 10; i++) {
    float ax, ay, az;
    if (accel.readMg(ax, ay, az)) {
      x = ax; y = ay; z = az;                       // última amostra crua
      sum += fabsf(sqrtf(ax*ax + ay*ay + az*az) - 1000.0f);
      n++;
    }
    if (digitalRead(PIN_LIS_INT1) == HIGH) int1 = true;
    delay(100);
  }
  float dev = n ? sum / n : 0;
  if (int1) motionInWindow = true;

  LOG("[gato] x=%+5.0f y=%+5.0f z=%+5.0f mg | dev=%4.0f | INT1=%d | %s",
      x, y, z, dev, int1, activityLabel(dev));

  // ciclo completo periodicamente
  if (++secs >= DEV_CYCLE_EVERY_S) {
    runCycle(motionInWindow);
    secs = 0;
    motionInWindow = false;
  }
#endif
}