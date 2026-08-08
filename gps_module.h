// ============================================================
// gps_module.h — UART + TinyGPS++, com o corte de alimentação
// (MOSFET) já previsto mas desativado até à fase 2.
// battery.h incluído aqui por ser pequeno.
// ============================================================
#pragma once
#include <TinyGPSPlus.h>
#include "config.h"
#include "fix.h"

class GpsModule {
  TinyGPSPlus _gps;
public:
  void begin() {
#if HAS_GPS_EN
    pinMode(PIN_GPS_EN, OUTPUT);
    digitalWrite(PIN_GPS_EN, HIGH);   // HIGH = MOSFET-P desligado
#endif
    Serial1.begin(GPS_BAUD, SERIAL_8N1, PIN_GPS_RX, PIN_GPS_TX);
  }

  void power(bool on) {
#if HAS_GPS_EN
    digitalWrite(PIN_GPS_EN, on ? LOW : HIGH);
    if (on) delay(100);               // arranque do módulo
#else
    (void)on;                         // bancada: GPS sempre alimentado
#endif
  }

  // Bloqueia até fix válido ou timeout. true = f preenchido.
  bool getFix(Fix &f, uint32_t timeoutMs) {
    power(true);
    uint32_t t0 = millis();
    while (millis() - t0 < timeoutMs) {
      while (Serial1.available()) _gps.encode(Serial1.read());
      if (_gps.location.isValid() && _gps.location.isUpdated()
          && _gps.date.isValid() && _gps.time.isValid()
          && _gps.satellites.value() >= GPS_MIN_SATS
          && _gps.hdop.value() <= GPS_MAX_HDOP) {
        f.lat  = (int32_t)(_gps.location.lat() * 1e7);
        f.lon  = (int32_t)(_gps.location.lng() * 1e7);
        f.sats = _gps.satellites.value();
        f.hdop = _gps.hdop.value();
        f.epoch = toEpoch();
        power(false);
        return true;
      }
      delay(20);
    }
    power(false);
    return false;
  }

private:
  uint32_t toEpoch() {
    // dias desde 1970 — suficiente e sem dependências de <time.h>
    int y = _gps.date.year(), m = _gps.date.month(), d = _gps.date.day();
    if (m <= 2) { y--; m += 12; }
    uint32_t days = 365UL*y + y/4 - y/100 + y/400 + (153UL*(m-3)+2)/5 + d - 719469UL;
    return days*86400UL + _gps.time.hour()*3600UL
         + _gps.time.minute()*60UL + _gps.time.second();
  }
};

// ---------- bateria ----------
inline uint8_t readBatteryPct() {
#if HAS_BATTERY_ADC
  uint32_t mv = 0;
  for (int i = 0; i < 8; i++) mv += analogReadMilliVolts(PIN_BAT_ADC);
  mv = (mv / 8) * 2;                       // divisor 1M/1M
  // LUT LiPo — a curva NÃO é linear
  static const struct { uint16_t mv; uint8_t pct; } lut[] = {
    {4200,100},{4060,90},{3980,80},{3920,70},{3870,60},
    {3820,50},{3780,40},{3740,30},{3680,20},{3550,10},{3300,3},{3000,0}
  };
  if (mv >= lut[0].mv) return 100;
  for (size_t i = 1; i < sizeof(lut)/sizeof(lut[0]); i++)
    if (mv >= lut[i].mv) {
      float t = float(mv - lut[i].mv) / float(lut[i-1].mv - lut[i].mv);
      return lut[i].pct + t * (lut[i-1].pct - lut[i].pct);
    }
  return 0;
#else
  return 0xFF;                             // sem leitura
#endif
}
