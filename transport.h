// ============================================================
// transport.h — abstração semântica (não "send bytes"!) + WiFi/MQTT.
// BLE e LoRa implementam a mesma interface mais tarde.
// Publica MQTT discovery para o Home Assistant criar as entidades.
// ============================================================
#pragma once
#include <WiFi.h>
#include <PubSubClient.h>
#include "config.h"
#include "fix.h"

class Transport {
public:
  virtual bool  isAvailable() = 0;                       // ex.: SSID visível?
  virtual bool  connect() = 0;
  virtual void  disconnect() = 0;
  virtual bool  sendFix(const Fix &f, bool home) = 0;    // posição atual, urgente
  virtual bool  sendBatch(std::function<bool(std::function<bool(const Fix&)>)> iter,
                          size_t n) = 0;                 // log, best-effort
  virtual ~Transport() {}
};

// ------------------------------------------------------------
class WifiMqttTransport : public Transport {
  WiFiClient _net;
  PubSubClient _mqtt{_net};
  bool _discoverySent = false;

public:
  // Scan rápido pelo SSID de casa — também serve de geofence "está em casa"
  bool isAvailable() override {
    int16_t n = WiFi.scanNetworks(false, false, false, HOME_SCAN_MS / 6);
    for (int16_t i = 0; i < n; i++)
      if (WiFi.SSID(i) == WIFI_SSID) { WiFi.scanDelete(); return true; }
    WiFi.scanDelete();
    return false;
  }

  bool connect() override {
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED) {
      if (millis() - t0 > WIFI_CONNECT_MS) return false;
      delay(100);
    }
    _mqtt.setServer(MQTT_HOST, MQTT_PORT);
    _mqtt.setBufferSize(768);
    if (!_mqtt.connect(DEVICE_ID, MQTT_USER, MQTT_PASSWD)) return false;
    if (!_discoverySent) { sendDiscovery(); _discoverySent = true; }
    return true;
  }

  void disconnect() override {
    _mqtt.disconnect();
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
  }

  bool sendFix(const Fix &f, bool home) override {
    char buf[192];
    // estado do device_tracker
    _mqtt.publish("gato/state", home ? "home" : "not_home", true);
    // atributos GPS (retained: HA lê após restart)
    snprintf(buf, sizeof(buf),
      "{\"latitude\":%.7f,\"longitude\":%.7f,\"gps_accuracy\":%d,"
      "\"battery_level\":%d,\"sats\":%d,\"last_seen\":%lu}",
      f.lat / 1e7, f.lon / 1e7, (int)(f.hdop / 100),
      f.battPct == 0xFF ? -1 : f.battPct, f.sats, (unsigned long)f.epoch);
    bool ok = _mqtt.publish("gato/attrs", buf, true);
    _mqtt.loop();
    return ok;
  }

  // Despeja o log: 1 mensagem MQTT por fix em gato/log (para Influx/Node-RED).
  bool sendBatch(std::function<bool(std::function<bool(const Fix&)>)> iter,
                 size_t n) override {
    (void)n;
    bool allOk = true;
    iter([&](const Fix &f) {
      char buf[160];
      snprintf(buf, sizeof(buf),
        "{\"lat\":%.7f,\"lon\":%.7f,\"epoch\":%lu,\"hdop\":%.2f,"
        "\"sats\":%d,\"batt\":%d}",
        f.lat / 1e7, f.lon / 1e7, (unsigned long)f.epoch, f.hdop / 100.0,
        f.sats, f.battPct == 0xFF ? -1 : f.battPct);
      if (!_mqtt.publish("gato/log", buf, false)) { allOk = false; return false; }
      _mqtt.loop();
      delay(10);                      // não afogar o broker
      return true;
    });
    return allOk;
  }

private:
  void sendDiscovery() {
    // device_tracker
    _mqtt.publish("homeassistant/device_tracker/gato/config",
      "{\"name\":\"Gato\",\"state_topic\":\"gato/state\","
      "\"json_attributes_topic\":\"gato/attrs\","
      "\"unique_id\":\"" DEVICE_ID "\",\"source_type\":\"gps\","
      "\"payload_home\":\"home\",\"payload_not_home\":\"not_home\","
      "\"device\":{\"identifiers\":[\"" DEVICE_ID "\"],\"name\":\"Cat Tracker\"}}",
      true);
    // sensor de bateria
    _mqtt.publish("homeassistant/sensor/gato_batt/config",
      "{\"name\":\"Gato bateria\",\"state_topic\":\"gato/attrs\","
      "\"value_template\":\"{{ value_json.battery_level }}\","
      "\"unit_of_measurement\":\"%\",\"device_class\":\"battery\","
      "\"unique_id\":\"" DEVICE_ID "_batt\","
      "\"device\":{\"identifiers\":[\"" DEVICE_ID "\"]}}",
      true);
    // last_seen (para detetar dados velhos!)
    _mqtt.publish("homeassistant/sensor/gato_seen/config",
      "{\"name\":\"Gato last seen\",\"state_topic\":\"gato/attrs\","
      "\"value_template\":\"{{ value_json.last_seen | int | timestamp_custom('%Y-%m-%dT%H:%M:%SZ') }}\","
      "\"device_class\":\"timestamp\",\"unique_id\":\"" DEVICE_ID "_seen\","
      "\"device\":{\"identifiers\":[\"" DEVICE_ID "\"]}}",
      true);
  }
};
