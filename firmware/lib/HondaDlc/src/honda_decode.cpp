#include "honda_decode.h"

namespace hdlc {

uint16_t decodeRpm(uint8_t hi, uint8_t lo, RpmFormula f) {
  const uint32_t raw = (uint32_t(hi) << 8) | lo;
  if (f == RpmFormula::Quarter) return uint16_t(raw / 4);
  // Двигатель стоит: период «бесконечный», ЭБУ отдаёт 0xFFFF.
  if (raw == 0xFFFF) return 0;
  const uint32_t rpm = 1875000UL / (raw + 1);
  return rpm > 0xFFFF ? 0xFFFF : uint16_t(rpm);
}

float decodeTempC(uint8_t raw) {
  // Полином 5-й степени по Хорнеру.
  const float x = raw;
  return 155.04149f +
         x * (-3.0414878f +
              x * (0.03952185f +
                   x * (-0.00029383913f +
                        x * (0.0000010792568f +
                             x * -0.0000000015618437f))));
}

float decodeMapKpa(uint8_t raw) { return raw * 0.716f - 5.0f; }

float decodeTpsPercent(uint8_t raw) { return (int(raw) - 24) / 2.0f; }

float decodeO2Volts(uint8_t raw) { return raw / 51.3f; }

float decodeBatteryVolts(uint8_t raw) { return raw / 10.45f; }

float decodeIgnitionDeg(uint8_t raw) { return (int(raw) - 24) / 4.0f; }

float decodeFuelTrimPercent(uint8_t raw) { return (int(raw) - 128) * (100.0f / 128.0f); }

float decodeIacvPercent(uint8_t raw) { return raw / 2.55f; }

size_t decodeDtcIndices(const uint8_t* table, size_t tableLen, uint8_t* out, size_t maxOut) {
  size_t n = 0;
  for (size_t i = 0; i < tableLen; ++i) {
    if ((table[i] >> 4) && n < maxOut) out[n++] = uint8_t(2 * i);
    if ((table[i] & 0x0F) && n < maxOut) out[n++] = uint8_t(2 * i + 1);
  }
  return n;
}

}  // namespace hdlc
