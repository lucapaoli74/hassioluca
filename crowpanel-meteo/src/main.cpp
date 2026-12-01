// Display meteo touch per Elecrow CrowPanel 7" (ESP32-S3) — copia di campingpoggiolo.it/meteo.html
#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>
#include <esp_sntp.h>
#include <lvgl.h>
#include "app.h"
#include "board.h"
#include "ui_common.h"
#include "weather.h"

WeatherData *g_wd = nullptr;
AppSettings g_set = {100, 15};

static Preferences prefs;
static char s_ssid[33] = "";
static char s_pass[65] = "";
static bool reconnectPaused = false;
static uint32_t lastReconnect = 0;
static bool wasConnected = false;
static int previewPct = -1;
static uint32_t previewUntil = 0;
static bool dimmed = false;

// ---------------- impostazioni ----------------
static void load_settings() {
  prefs.begin("meteo", true);
  prefs.getString("ssid", s_ssid, sizeof(s_ssid));
  prefs.getString("pass", s_pass, sizeof(s_pass));
  g_set.briDay = prefs.getUChar("briDay", 100);
  g_set.briNight = prefs.getUChar("briNight", 15);
  prefs.end();
}
void app_save_settings() {
  prefs.begin("meteo", false);
  prefs.putUChar("briDay", g_set.briDay);
  prefs.putUChar("briNight", g_set.briNight);
  prefs.end();
}

// ---------------- Wi-Fi ----------------
bool app_wifi_connected() { return WiFi.status() == WL_CONNECTED; }
bool app_has_credentials() { return s_ssid[0] != 0; }
const char *app_wifi_ssid() { return s_ssid; }
void app_wifi_pause_reconnect(bool p) { reconnectPaused = p; }

// ssid == nullptr: riconnetti con le credenziali salvate.
// save == true: salva in memoria (NVS) le credenziali che hanno funzionato.
void app_wifi_connect(const char *ssid, const char *pass, bool save) {
  if (save && ssid) {
    strlcpy(s_ssid, ssid, sizeof(s_ssid));
    strlcpy(s_pass, pass ? pass : "", sizeof(s_pass));
    prefs.begin("meteo", false);
    prefs.putString("ssid", s_ssid);
    prefs.putString("pass", s_pass);
    prefs.end();
    Serial.printf("[wifi] rete salvata: %s\n", s_ssid);
    return;  // già connessi con queste credenziali
  }
  const char *ss = ssid ? ssid : s_ssid;
  const char *pp = ssid ? (pass ? pass : "") : s_pass;
  if (!ss[0]) return;
  WiFi.disconnect(false);
  delay(50);
  WiFi.begin(ss, pp[0] ? pp : nullptr);
  lastReconnect = millis();
  Serial.printf("[wifi] connessione a %s\n", ss);
}
void app_wifi_forget() {
  s_ssid[0] = s_pass[0] = 0;
  prefs.begin("meteo", false);
  prefs.remove("ssid");
  prefs.remove("pass");
  prefs.end();
}

static void wifi_service() {
  bool c = app_wifi_connected();
  if (c && !wasConnected) {
    Serial.printf("[wifi] connesso, IP %s, RSSI %d\n", WiFi.localIP().toString().c_str(), WiFi.RSSI());
    weather_request_now();
  }
  wasConnected = c;
  if (!c && !reconnectPaused && app_has_credentials() && millis() - lastReconnect > 30000) {
    app_wifi_connect(nullptr, nullptr, false);
  }
}

// ---------------- luminosità ----------------
static bool is_night() {
  if (!time_valid()) return false;
  time_t now = time(nullptr);
  struct tm tm;
  localtime_r(&now, &tm);
  return tm.tm_hour >= 22 || tm.tm_hour < 7;
}
void app_preview_brightness(uint8_t pct) {
  previewPct = pct;
  previewUntil = millis() + 3000;
  board_set_brightness(pct);
}
void app_apply_brightness() {
  if (previewPct >= 0 && millis() < previewUntil) return;
  previewPct = -1;
  bool night = is_night();
  bool recentTouch = millis() - board_last_touch_ms() < 60000 && board_last_touch_ms() != 0;
  uint8_t target = g_set.briDay;
  if (night && !recentTouch) target = g_set.briNight;
  dimmed = target < g_set.briDay;
  // di notte, a schermo attenuato, il primo tocco riaccende soltanto
  board_swallow_next_touch(dimmed);
  static int last = -1;
  if (target != last) {
    board_set_brightness(target);
    last = target;
  }
}

// ---------------- dati ----------------
static void take_data() {
  WeatherData *w = weather_take_new();
  if (!w) return;
  WeatherData *old = g_wd;
  g_wd = w;
  ui_main_update();
  ui_chart_update();
  wd_free(old);
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.printf("\n=== Meteo CrowPanel %s ===\n", FW_VERSION);
  Serial.printf("Chip %s rev %d, %d core, flash %u MB, PSRAM %u MB\n", ESP.getChipModel(), ESP.getChipRevision(),
                ESP.getChipCores(), (unsigned)(ESP.getFlashChipSize() >> 20), (unsigned)(ESP.getPsramSize() >> 20));

  load_settings();
  board_init();

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  WiFi.setHostname("meteo-crowpanel");

  // Ora italiana con cambio automatico ora legale
  configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "pool.ntp.org", "time.google.com", "ntp1.inrim.it");

  bg_set_cond("partly");
  ui_main_create();
  if (app_has_credentials()) {
    ui_main_show();
    app_wifi_connect(nullptr, nullptr, false);
  } else {
    ui_main_show();
    ui_wifi_open(false);
  }
  lv_timer_handler();
  board_set_brightness(g_set.briDay);
  weather_start();
}

void loop() {
  lv_timer_handler();
  static uint32_t t1 = 0, t2 = 0;
  uint32_t now = millis();
  if (now - t2 >= 200) {
    t2 = now;
    take_data();
    app_apply_brightness();
  }
  if (now - t1 >= 1000) {
    t1 = now;
    wifi_service();
    ui_main_tick();
    ui_settings_tick();
  }
  delay(4);
}
