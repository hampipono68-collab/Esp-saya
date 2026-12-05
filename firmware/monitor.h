#pragma once
#include <Arduino.h>
// Meneruskan Serial ke USB dan ke Serial Monitor WiFi
class ArduinoIOSMonitor : public Stream {
 public:
  template <class... A> void begin(A... a) { Serial.begin(a...); }
  void end() { Serial.end(); }
  void setDebugOutput(bool v) { Serial.setDebugOutput(v); }
  size_t write(uint8_t c) override;
  using Print::write;
  int available() override;
  int read() override;
  int peek() override;
  void flush() { Serial.flush(); }
  operator bool() const { return true; }
};
extern ArduinoIOSMonitor IOSSerial;
#ifndef IOS_CORE
#define Serial IOSSerial
#endif
