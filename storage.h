// ============================================================
// storage.h — log de fixes na flash interna (LittleFS).
// Append binário de structs Fix; despeja e limpa após upload.
// ~420 bytes/dia a 30 fixes — a flash interna chega e sobra.
// ============================================================
#pragma once
#include <LittleFS.h>
#include "config.h"
#include "fix.h"

class FixLog {
public:
  bool begin() { return LittleFS.begin(true); }   // true = formata na 1ª vez

  bool append(const Fix &f) {
    // rotação: se encheu, descarta a metade mais antiga
    File r = LittleFS.open(LOG_FILE, "r");
    if (r && r.size() + sizeof(Fix) > LOG_MAX_BYTES) {
      size_t keep = (r.size() / sizeof(Fix) / 2) * sizeof(Fix);
      r.seek(r.size() - keep);
      File w = LittleFS.open("/fixes.tmp", "w");
      uint8_t buf[64];
      while (r.available()) w.write(buf, r.read(buf, min((size_t)64, (size_t)r.available())));
      w.close(); r.close();
      LittleFS.remove(LOG_FILE);
      LittleFS.rename("/fixes.tmp", LOG_FILE);
    } else if (r) r.close();

    File f2 = LittleFS.open(LOG_FILE, "a");
    if (!f2) return false;
    size_t n = f2.write((const uint8_t*)&f, sizeof(Fix));
    f2.close();
    return n == sizeof(Fix);
  }

  size_t count() {
    File f = LittleFS.open(LOG_FILE, "r");
    if (!f) return 0;
    size_t n = f.size() / sizeof(Fix);
    f.close();
    return n;
  }

  // Itera todos os fixes guardados; cb devolve false para abortar.
  bool forEach(std::function<bool(const Fix&)> cb) {
    File f = LittleFS.open(LOG_FILE, "r");
    if (!f) return true;
    Fix fx;
    while (f.read((uint8_t*)&fx, sizeof(Fix)) == sizeof(Fix))
      if (!cb(fx)) { f.close(); return false; }
    f.close();
    return true;
  }

  void clear() { LittleFS.remove(LOG_FILE); }
};
