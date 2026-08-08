// ============================================================
// lis3dh.h — driver mínimo por registos (I²C), só o que o tracker usa:
// low-power 10 Hz + interrupt de movimento no INT1.
// Verifica o WHO_AM_I: se fores dono de um LIS3DSH (0x3F), este driver
// NÃO serve — os registos são outros. O código avisa e pára.
// ============================================================
#pragma once
#include <Wire.h>

class Lis3dh {
  static constexpr uint8_t REG_WHO_AM_I = 0x0F;
  static constexpr uint8_t REG_CTRL1    = 0x20;
  static constexpr uint8_t REG_CTRL2    = 0x21;
  static constexpr uint8_t REG_CTRL3    = 0x22;
  static constexpr uint8_t REG_CTRL4    = 0x23;
  static constexpr uint8_t REG_CTRL5    = 0x24;
  static constexpr uint8_t REG_REFERENCE= 0x26;
  static constexpr uint8_t REG_INT1_CFG = 0x30;
  static constexpr uint8_t REG_INT1_SRC = 0x31;
  static constexpr uint8_t REG_INT1_THS = 0x32;
  static constexpr uint8_t REG_INT1_DUR = 0x33;

  uint8_t _addr = 0x18;   // SDO→GND. (SDO→3V3 seria 0x19)

  void wr(uint8_t reg, uint8_t val) {
    Wire.beginTransmission(_addr);
    Wire.write(reg); Wire.write(val);
    Wire.endTransmission();
  }
  uint8_t rd(uint8_t reg) {
    Wire.beginTransmission(_addr);
    Wire.write(reg);
    Wire.endTransmission(false);
    Wire.requestFrom(_addr, (uint8_t)1);
    return Wire.available() ? Wire.read() : 0xFF;
  }

public:
  // Devolve: 0 = OK (LIS3DH), 1 = não responde, 2 = é um LIS3DSH, 3 = chip desconhecido
  int begin(uint8_t motionThs, uint8_t motionDur) {
    // tenta os dois endereços
    for (uint8_t a : {0x18, 0x19}) {
      _addr = a;
      uint8_t who = rd(REG_WHO_AM_I);
      if (who == 0x33) goto found;
      if (who == 0x3F) return 2;        // LIS3DSH — registos diferentes!
    }
    return 1;
  found:
    wr(REG_CTRL1, 0x2F);      // ODR 10 Hz, low-power, XYZ ativos
    wr(REG_CTRL2, 0x01);      // high-pass aplicado ao interrupt (só AC → ignora gravidade)
    wr(REG_CTRL3, 0x40);      // evento IA1 → pino INT1
    wr(REG_CTRL4, 0x00);      // ±2g
    wr(REG_CTRL5, 0x00);      // sem latch: INT1 alto enquanto há movimento
    wr(REG_INT1_THS, motionThs);
    wr(REG_INT1_DUR, motionDur);
    (void)rd(REG_REFERENCE);  // reset do filtro HP à orientação atual
    wr(REG_INT1_CFG, 0x2A);   // OR de X/Y/Z acima do limiar
    return 0;
  }

  // Lê e limpa a fonte do interrupt (chamar ao acordar)
  uint8_t clearInt() { return rd(REG_INT1_SRC); }

  // Aceleração em mg (modo low-power = 8 bits, ±2g → ~16 mg/LSB)
  bool readMg(float &x, float &y, float &z) {
    Wire.beginTransmission(_addr);
    Wire.write(0x28 | 0x80);          // OUT_X_L com auto-incremento
    if (Wire.endTransmission(false) != 0) return false;
    Wire.requestFrom(_addr, (uint8_t)6);
    if (Wire.available() < 6) return false;
    uint8_t b[6];
    for (auto &v : b) v = Wire.read();
    x = (int8_t)b[1] * 15.6f;         // byte alto = valor em low-power
    y = (int8_t)b[3] * 15.6f;
    z = (int8_t)b[5] * 15.6f;
    return true;
  }
};
