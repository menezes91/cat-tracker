// ============================================================
// transport.h — abstração semântica (não "send bytes"!) + WiFi/HTTPS.
// BLE e LoRa implementam a mesma interface mais tarde.
//
// Um ciclo = um sendReport(): liga o WiFi, despeja estado + log em
// POSTs de UPLOAD_MAX_BATCH fixes, desliga. O servidor responde, por
// isso ao contrário do MQTT sabemos mesmo se os dados chegaram.
// ============================================================
#pragma once
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <functional>
#include "config.h"
#include "fix.h"

class Transport {
public:
  virtual bool isAvailable() = 0;                    // ex.: SSID visível?
  // Envia estado + todos os fixes do log. true = servidor aceitou tudo.
  virtual bool sendReport(bool home, uint8_t batt,
                          std::function<bool(std::function<bool(const Fix&)>)> iter,
                          size_t n) = 0;
  virtual ~Transport() {}
};

// ------------------------------------------------------------
class HttpsTransport : public Transport {
public:
  // Scan rápido pelo SSID de casa — também serve de geofence "está em casa"
  bool isAvailable() override {
    int16_t n = WiFi.scanNetworks(false, false, false, HOME_SCAN_MS / 6);
    for (int16_t i = 0; i < n; i++)
      if (WiFi.SSID(i) == WIFI_SSID) { WiFi.scanDelete(); return true; }
    WiFi.scanDelete();
    return false;
  }

  bool sendReport(bool home, uint8_t batt,
                  std::function<bool(std::function<bool(const Fix&)>)> iter,
                  size_t n) override {
    if (!wifiUp()) return false;

    bool ok = true;
    size_t sent = 0;
    do {
      String body;
      size_t inBatch = buildBody(body, home, batt, iter, sent);
      ok = post(body);
      if (!ok) break;
      sent += inBatch;
    } while (sent < n);

    wifiDown();
    return ok;
  }

private:
  bool wifiUp() {
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED) {
      if (millis() - t0 > WIFI_CONNECT_MS) { wifiDown(); return false; }
      delay(100);
    }
    return true;
  }

  void wifiDown() {
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
  }

  // Constrói o JSON saltando os `skip` fixes já enviados.
  // Devolve quantos fixes entraram neste corpo.
  size_t buildBody(String &body, bool home, uint8_t batt,
                   std::function<bool(std::function<bool(const Fix&)>)> iter,
                   size_t skip) {
    char head[96];
    snprintf(head, sizeof(head), "{\"device\":\"%s\",\"home\":%s,\"batt\":",
             DEVICE_ID, home ? "true" : "false");
    body.reserve(UPLOAD_MAX_BATCH * 96 + 128);
    body = head;
    appendBatt(body, batt);
    body += ",\"fixes\":[";

    size_t idx = 0, taken = 0;
    iter([&](const Fix &f) {
      if (idx++ < skip) return true;                  // já foi num POST anterior
      if (taken >= UPLOAD_MAX_BATCH) return false;    // enche o próximo
      if (taken) body += ',';
      char buf[128];
      snprintf(buf, sizeof(buf),
        "{\"lat\":%.7f,\"lon\":%.7f,\"epoch\":%lu,\"hdop\":%.2f,\"sats\":%u,\"batt\":",
        f.lat / 1e7, f.lon / 1e7, (unsigned long)f.epoch, f.hdop / 100.0, f.sats);
      body += buf;
      appendBatt(body, f.battPct);
      body += '}';
      taken++;
      return true;
    });

    body += "]}";
    return taken;
  }

  // 0xFF = sem leitura de bateria → null, para a app distinguir de 0%
  static void appendBatt(String &s, uint8_t b) {
    if (b == 0xFF) s += "null";
    else           s += (int)b;
  }

  bool post(const String &body) {
    WiFiClientSecure net;
    // Sem validação de certificado por agora. O servidor não autentica o
    // dispositivo, portanto não há credencial a proteger — mas isto quer
    // dizer que a ligação é confidencial e não autêntica.
    net.setInsecure();

    HTTPClient http;
    http.setTimeout(HTTP_TIMEOUT_MS);
    if (!http.begin(net, INGEST_URL)) return false;
    http.addHeader("Content-Type", "application/json");
    int code = http.POST((uint8_t*)body.c_str(), body.length());
    http.end();
    return code >= 200 && code < 300;
  }
};
