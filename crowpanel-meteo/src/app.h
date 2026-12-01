#pragma once
#include <lvgl.h>
#include "weather.h"

struct AppSettings {
  uint8_t briDay;    // % luminosità di giorno
  uint8_t briNight;  // % luminosità dalle 22 alle 7
};

extern WeatherData *g_wd;   // ultimi dati validi (nullptr finché non arriva il primo download)
extern AppSettings g_set;

void app_save_settings();
void app_apply_brightness();          // ricalcola la luminosità (giorno/notte/tocco)
void app_preview_brightness(uint8_t pct);

// Wi-Fi
bool app_wifi_connected();
bool app_has_credentials();
const char *app_wifi_ssid();
void app_wifi_connect(const char *ssid, const char *pass, bool save);
void app_wifi_forget();

// Schermate
void ui_main_create();
void ui_main_show();
void ui_main_update();   // nuovi dati
void ui_main_tick();     // ogni secondo: orologio e pallino "live"

void ui_chart_open(const char *key);
void ui_chart_update();  // nuovi dati mentre il grafico è aperto
bool ui_chart_active();

void ui_settings_open();
void ui_wifi_open(bool cancellable);
void ui_settings_tick();
