#pragma once
#include "Arduino.h"
typedef enum { WL_IDLE_STATUS = 0, WL_NO_SSID_AVAIL = 1, WL_CONNECTED = 3, WL_CONNECT_FAILED = 4, WL_DISCONNECTED = 6 } wl_status_t;
#define WIFI_SCAN_RUNNING (-1)
#define WIFI_SCAN_FAILED (-2)
enum { WIFI_AUTH_OPEN = 0, WIFI_AUTH_WPA2_PSK = 3 };
struct IPStub { String toString() const { return String("192.168.1.57"); } };
struct WiFiStub {
  wl_status_t st = WL_CONNECTED;
  wl_status_t status() { return st; }
  String SSID() { return String("Casa-WiFi"); }
  int RSSI() { return -58; }
  IPStub localIP() { return IPStub(); }
  String macAddress() { return String("74:4D:BD:12:34:56"); }
  int scanNetworks(bool, bool) { return WIFI_SCAN_RUNNING; }
  int scanComplete() { return 6; }
  void scanDelete() {}
  String SSID(int i) { static const char *n[] = {"Casa-WiFi", "Casa-WiFi-5G", "Vodafone-A1B2C3", "TIM-98765432", "Ospiti", "FRITZ!Box 7530"}; return String(n[i]); }
  int RSSI(int i) { static const int r[] = {-52, -61, -70, -78, -66, -85}; return r[i]; }
  int encryptionType(int i) { return i == 4 ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2_PSK; }
  void disconnect(bool) {}
};
extern WiFiStub WiFi;
