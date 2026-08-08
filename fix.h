// ============================================================
// fix.h — estrutura de posição partilhada por storage e transportes
// ============================================================
#pragma once
#include <stdint.h>

struct __attribute__((packed)) Fix {
  int32_t  lat;      // graus × 1e7
  int32_t  lon;      // graus × 1e7
  uint32_t epoch;    // UTC (do próprio GPS)
  uint16_t hdop;     // × 100
  uint8_t  sats;
  uint8_t  battPct;  // 0-100; 0xFF = sem leitura
};                   // 16 bytes
