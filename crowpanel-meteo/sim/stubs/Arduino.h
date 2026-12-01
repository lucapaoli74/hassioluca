// Sostituto minimo di Arduino.h per il simulatore su PC.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <time.h>
#include <sys/time.h>
#include "esp_heap_caps.h"
#ifdef __cplusplus
extern "C" {
#endif
uint32_t millis(void);
void delay(uint32_t ms);
#ifdef __cplusplus
}
#include <string>
class String {
  std::string s;
public:
  String(const char *c = "") : s(c) {}
  String(const std::string &x) : s(x) {}
  const char *c_str() const { return s.c_str(); }
  size_t length() const { return s.size(); }
};
struct SerialStub { template <class... A> void printf(const char *f, A... a) { ::printf(f, a...); } void println(const char *t) { puts(t); } };
extern SerialStub Serial;
struct EspStub {
  const char *getChipModel() { return "ESP32-S3"; }
  int getChipRevision() { return 0; }
  int getCpuFreqMHz() { return 240; }
  uint32_t getFlashChipSize() { return 4u << 20; }
  uint32_t getPsramSize() { return 8u << 20; }
  int getChipCores() { return 2; }
};
extern EspStub ESP;
#endif
