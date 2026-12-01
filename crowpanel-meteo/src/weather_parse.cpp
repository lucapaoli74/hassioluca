// Parsing di meteo.json (senza dipendenze di rete: usato anche dal simulatore su PC).
#include "weather.h"
#include <ArduinoJson.h>
#include <esp_heap_caps.h>
#include <math.h>
#include <string.h>
#include <stdio.h>

static void *ps_alloc(size_t n) { return heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }
static void *psr_calloc(size_t n, size_t s) { return heap_caps_calloc(n, s, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }

// ArduinoJson: tutta la memoria del documento in PSRAM.
struct SpiRamAllocator : ArduinoJson::Allocator {
  void *allocate(size_t n) override { return ps_alloc(n); }
  void deallocate(void *p) override { heap_caps_free(p); }
  void *reallocate(void *p, size_t n) override { return heap_caps_realloc(p, n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }
};
static SpiRamAllocator spiAlloc;

const CurItem *wd_cur(const WeatherData *w, const char *key) {
  if (!w) return nullptr;
  for (int i = 0; i < w->nCur; i++)
    if (!strcmp(w->cur[i].key, key)) return &w->cur[i];
  return nullptr;
}

static void ts_free(TimeSeries &s) {
  if (s.t) heap_caps_free(s.t);
  for (int i = 0; i < S_COUNT; i++) if (s.v[i]) heap_caps_free(s.v[i]);
  memset(&s, 0, sizeof(s));
}

void wd_free(WeatherData *w) {
  if (!w) return;
  ts_free(w->day);
  ts_free(w->week);
  if (w->rainT) heap_caps_free(w->rainT);
  if (w->rainV) heap_caps_free(w->rainV);
  if (w->days) heap_caps_free(w->days);
  heap_caps_free(w);
}

static float num(JsonVariantConst v) {
  if (v.isNull() || !v.is<float>()) return NAN;
  return v.as<float>();
}

static void copyStr(char *dst, size_t n, JsonVariantConst v) {
  const char *s = v.is<const char *>() ? v.as<const char *>() : nullptr;
  if (!s) { dst[0] = 0; return; }
  strlcpy(dst, s, n);
}

static void parseSeries(JsonObjectConst o, TimeSeries &s) {
  memset(&s, 0, sizeof(s));
  JsonArrayConst t = o["t"];
  if (t.isNull()) return;
  int n = t.size();
  if (n <= 0) return;
  s.t = (int64_t *)psr_calloc(n, sizeof(int64_t));
  static const char *names[S_COUNT] = {"temp", "humidity", "wind", "gust", "pressure", "solar"};
  for (int k = 0; k < S_COUNT; k++) s.v[k] = (float *)psr_calloc(n, sizeof(float));
  if (!s.t) { ts_free(s); return; }
  int i = 0;
  for (JsonVariantConst x : t) { s.t[i++] = x.isNull() ? 0 : x.as<int64_t>(); if (i >= n) break; }
  for (int k = 0; k < S_COUNT; k++) {
    if (!s.v[k]) continue;
    for (int j = 0; j < n; j++) s.v[k][j] = NAN;
    JsonArrayConst a = o[names[k]];
    if (a.isNull()) continue;
    int j = 0;
    for (JsonVariantConst x : a) { if (j >= n) break; s.v[k][j++] = num(x); }
  }
  s.n = n;
}

WeatherData *weather_parse(const uint8_t *buf, size_t len, char *err, size_t errn) {
  JsonDocument doc(&spiAlloc);
  DeserializationError e = deserializeJson(doc, (const char *)buf, len);
  if (e) { snprintf(err, errn, "JSON non valido: %s", e.c_str()); return nullptr; }
  WeatherData *w = (WeatherData *)psr_calloc(1, sizeof(WeatherData));
  if (!w) { strlcpy(err, "memoria esaurita", errn); return nullptr; }
  w->bytes = len;
  w->altitude = INT32_MIN;

  JsonObjectConst cur = doc["cur"];
  for (JsonPairConst kv : cur) {
    if (w->nCur >= MAX_CUR) break;
    CurItem &c = w->cur[w->nCur++];
    strlcpy(c.key, kv.key().c_str(), sizeof(c.key));
    c.v = num(kv.value()["v"]);
    copyStr(c.t, sizeof(c.t), kv.value()["t"]);
    copyStr(c.l, sizeof(c.l), kv.value()["l"]);
  }
  for (JsonVariantConst f : doc["fields"].as<JsonArrayConst>()) {
    if (w->nFields >= MAX_FIELDS) break;
    if (f.is<const char *>()) strlcpy(w->fields[w->nFields++], f.as<const char *>(), 24);
  }
  copyStr(w->cond, sizeof(w->cond), doc["cond"]);
  w->night = doc["night"].as<bool>();
  w->updated = doc["updated"].isNull() ? 0 : doc["updated"].as<int64_t>();
  copyStr(w->title, sizeof(w->title), doc["title"]);
  copyStr(w->location, sizeof(w->location), doc["location"]);
  if (!doc["altitude"].isNull()) w->altitude = doc["altitude"].as<int>();
  JsonObjectConst mm = doc["minmax"];
  if (!mm.isNull()) {
    w->hasMinmax = true;
    w->mmMin = num(mm["min"]);
    w->mmMax = num(mm["max"]);
    copyStr(w->minAt, sizeof(w->minAt), mm["min_at"]);
    copyStr(w->maxAt, sizeof(w->maxAt), mm["max_at"]);
  }
  parseSeries(doc["day"], w->day);
  parseSeries(doc["week"], w->week);

  JsonArrayConst r = doc["rain24"];
  if (!r.isNull() && r.size() > 0) {
    int n = r.size();
    w->rainT = (int64_t *)psr_calloc(n, sizeof(int64_t));
    w->rainV = (float *)psr_calloc(n, sizeof(float));
    if (w->rainT && w->rainV) {
      for (JsonArrayConst p : r) {
        if (w->nRain24 >= n) break;
        w->rainT[w->nRain24] = p[0].as<int64_t>();
        w->rainV[w->nRain24] = num(p[1]);
        w->nRain24++;
      }
    }
  }
  JsonArrayConst ds = doc["days"];
  if (!ds.isNull() && ds.size() > 0) {
    int n = ds.size();
    w->days = (DayRec *)psr_calloc(n, sizeof(DayRec));
    if (w->days) {
      for (JsonObjectConst d : ds) {
        if (w->nDays >= n) break;
        const char *s = d["d"] | "";
        int y = 0, m = 0, dd = 0;
        if (sscanf(s, "%d-%d-%d", &y, &m, &dd) != 3) continue;
        DayRec &x = w->days[w->nDays++];
        x.y = y; x.m = m; x.d = dd;
        x.tmin = num(d["tmin"]); x.tmax = num(d["tmax"]);
        x.rain = num(d["rain"]); x.gust = num(d["gust"]);
        x.hmin = num(d["hmin"]); x.hmax = num(d["hmax"]);
      }
    }
  }
  return w;
}

