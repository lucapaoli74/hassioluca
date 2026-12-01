// Dati meteo scaricati da https://www.campingpoggiolo.it/meteo.json
#pragma once
#include <Arduino.h>

#define METEO_URL "https://www.campingpoggiolo.it/meteo.json"
#define MAX_CUR 48
#define MAX_FIELDS 40

enum SeriesId { S_TEMP, S_HUM, S_WIND, S_GUST, S_PRES, S_SOLAR, S_COUNT };

struct CurItem {
  char key[24];
  char t[32];   // testo formattato con unità, es. "12,4°C"
  char l[48];   // etichetta
  float v;      // NAN se assente
};

struct TimeSeries {
  int n;
  int64_t *t;          // ms Unix
  float *v[S_COUNT];   // NAN = null
};

struct DayRec {
  int16_t y;
  int8_t m, d;
  float tmin, tmax, rain, gust, hmin, hmax;  // NAN se assenti
};

struct WeatherData {
  int nCur;
  CurItem cur[MAX_CUR];
  int nFields;
  char fields[MAX_FIELDS][24];
  char cond[12];
  bool night;
  int64_t updated;  // 0 = null
  char title[128];
  char location[128];
  int altitude;     // INT32_MIN se assente
  bool hasMinmax;
  float mmMin, mmMax;
  char minAt[12], maxAt[12];
  TimeSeries day, week;
  int nRain24;
  int64_t *rainT;
  float *rainV;
  int nDays;
  DayRec *days;
  size_t bytes;     // dimensione del JSON scaricato
};

const CurItem *wd_cur(const WeatherData *w, const char *key);
void wd_free(WeatherData *w);
WeatherData *weather_parse(const uint8_t *buf, size_t len, char *err, size_t errn);

// Avvia il task di download (core 0). Scarica subito e poi ogni 60 s.
void weather_start();
// Chiede un download immediato (es. appena connessi al Wi-Fi).
void weather_request_now();
// Se è arrivato un nuovo set di dati lo restituisce (il chiamante ne diventa proprietario).
WeatherData *weather_take_new();

struct WeatherStatus {
  uint32_t lastOkMs;      // millis() dell'ultimo download riuscito (0 = mai)
  uint32_t lastTryMs;
  int consecutiveFails;
  int httpCode;
  char lastError[64];
  uint32_t okCount, failCount;
};
WeatherStatus weather_status();
