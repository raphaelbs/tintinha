#pragma once
// Minimal PCF85063A driver: UTC time + alarm interrupt (INT pin pulls low when the alarm fires).
#include <Arduino.h>
#include <Wire.h>

namespace civil {
// Howard Hinnant's date algorithms (proleptic Gregorian, UTC).
inline int32_t daysFromCivil(int y, int m, int d) {
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const int yoe = y - era * 400;
  const int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}
inline void civilFromDays(int32_t z, int &y, int &m, int &d) {
  z += 719468;
  const int era = (z >= 0 ? z : z - 146096) / 146097;
  const int doe = z - era * 146097;
  const int yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const int doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const int mp = (5 * doy + 2) / 153;
  d = doy - (153 * mp + 2) / 5 + 1;
  m = mp + (mp < 10 ? 3 : -9);
  y = yoe + era * 400 + (m <= 2);
}
}  // namespace civil

class PCF85063 {
 public:
  static constexpr uint8_t ADDR = 0x51;

  bool begin() {
    Wire.beginTransmission(ADDR);
    return Wire.endTransmission() == 0;
  }

  // false if the oscillator stopped (battery/power lost) or the date is implausible.
  bool readEpoch(uint32_t &epoch) {
    uint8_t r[7];
    if (!readRegs(0x04, r, 7)) return false;
    const bool stopped = r[0] & 0x80;
    const int s = bcd(r[0] & 0x7F), mi = bcd(r[1] & 0x7F), h = bcd(r[2] & 0x3F);
    const int d = bcd(r[3] & 0x3F), mo = bcd(r[5] & 0x1F), y = 2000 + bcd(r[6]);
    if (mo < 1 || mo > 12 || d < 1) return false;
    epoch = (uint32_t)civil::daysFromCivil(y, mo, d) * 86400u + h * 3600u + mi * 60u + s;
    return !stopped && y >= 2025;
  }

  bool setEpoch(uint32_t epoch) {
    int y, mo, d;
    civil::civilFromDays(epoch / 86400, y, mo, d);
    const uint32_t sod = epoch % 86400;
    const uint8_t wd = (epoch / 86400 + 4) % 7;  // 1970-01-01 was a Thursday
    uint8_t r[7] = {dec(sod % 60), dec(sod / 60 % 60), dec(sod / 3600), dec(d), wd, dec(mo), dec(y - 2000)};
    return writeRegs(0x04, r, 7);  // writing seconds also clears the OS (oscillator stopped) flag
  }

  // Fire at this UTC second (matches second+minute+hour+day, so up to ~28 days ahead).
  bool setAlarm(uint32_t epoch) {
    int y, mo, d;
    civil::civilFromDays(epoch / 86400, y, mo, d);
    const uint32_t sod = epoch % 86400;
    // AEN bit (bit7) = 0 enables that field; weekday field disabled.
    uint8_t r[5] = {dec(sod % 60), dec(sod / 60 % 60), dec(sod / 3600), dec(d), 0x80};
    if (!writeRegs(0x0B, r, 5)) return false;
    return writeReg(0x01, 0x80 | 0x07);  // AIE on, AF cleared, CLKOUT off
  }

  bool disableAlarm() { return writeReg(0x01, 0x07); }  // AIE off, AF cleared, CLKOUT off

 private:
  static uint8_t bcd(uint8_t v) { return (v >> 4) * 10 + (v & 0x0F); }
  static uint8_t dec(uint32_t v) { return ((v / 10) << 4) | (v % 10); }
  bool writeReg(uint8_t reg, uint8_t v) { return writeRegs(reg, &v, 1); }
  bool writeRegs(uint8_t reg, const uint8_t *buf, size_t n) {
    Wire.beginTransmission(ADDR);
    Wire.write(reg);
    Wire.write(buf, n);
    return Wire.endTransmission() == 0;
  }
  bool readRegs(uint8_t reg, uint8_t *buf, size_t n) {
    Wire.beginTransmission(ADDR);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(ADDR, (uint8_t)n) != n) return false;
    for (size_t i = 0; i < n; i++) buf[i] = Wire.read();
    return true;
  }
};
