// What the game needs from the hardware. Implemented by the ESP32 firmware
// (src/main.cpp) and by the desktop test build (host/sim.cpp).
#pragma once
#include <stdint.h>

namespace bb {

struct World;

enum Button : uint8_t { BTN_A = 1, BTN_B = 2, BTN_C = 4 };

class Platform {
 public:
  virtual ~Platform() {}
  virtual uint32_t now() = 0;               // local time, seconds since 1970
  virtual void setTime(uint32_t t) = 0;
  virtual void beep(uint16_t freq, uint16_t ms) = 0;
  virtual uint32_t random32() = 0;
  virtual void save(const World &w) = 0;
  virtual int batteryPercent() = 0;         // -1 if unknown
  virtual bool charging() = 0;
  // Device-to-device link. The ESP32 firmware runs the ESP-NOW radio and the
  // 3.5 mm cable together and uses whichever reaches the other device
  // (wireless is only a hint). Host and guest swap the two cable data wires
  // so a plain straight cable works.
  virtual void linkBegin(bool host, bool wireless) = 0;
  virtual void linkEnd() = 0;
  virtual int linkRead(uint8_t *buf, int max) = 0;
  virtual void linkWrite(const uint8_t *buf, int n) = 0;
  // Running count of pulses from the shake (vibration) switch. Devices
  // without one return 0, and the A button charges power instead.
  virtual uint16_t shakeCount() { return 0; }
  // Settings: backlight 1..5 (5 = full) and buzzer loudness 0..3 (0 = off).
  virtual void setBrightness(uint8_t level) { (void)level; }
  virtual void setVolume(uint8_t level) { (void)level; }
  // False skips the first-run keeper name / birthday screens (tests).
  virtual bool firstRun() { return true; }
};

}  // namespace bb
