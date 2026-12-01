#include "weather.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <esp_heap_caps.h>
#include <time.h>
#include <math.h>
#include "root_ca.h"

// Buffer di download che cresce in PSRAM.
class PsramSink : public Stream {
public:
  uint8_t *buf = nullptr;
  size_t len = 0, cap = 0;
  bool oom = false;
  ~PsramSink() { if (buf) heap_caps_free(buf); }
  size_t write(uint8_t c) override { return write(&c, 1); }
  size_t write(const uint8_t *d, size_t n) override {
    if (len + n + 1 > cap) {
      size_t nc = cap ? cap * 2 : 64 * 1024;
      while (nc < len + n + 1) nc *= 2;
      uint8_t *nb = (uint8_t *)heap_caps_realloc(buf, nc, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
      if (!nb) { oom = true; return 0; }
      buf = nb;
      cap = nc;
    }
    memcpy(buf + len, d, n);
    len += n;
    buf[len] = 0;
    return n;
  }
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  void flush() override {}
};


// ---------------- task di download ----------------
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static WeatherData *pending = nullptr;
static WeatherStatus st = {};
static TaskHandle_t task = nullptr;

static bool fetchOnce() {
  char err[64] = "";
  int code = 0;
  WeatherData *w = nullptr;
  {
    WiFiClientSecure client;
    client.setCACert(ROOT_CA_BUNDLE);
    HTTPClient http;
    char url[96];
    time_t now = time(nullptr);
    snprintf(url, sizeof(url), METEO_URL "?t=%lld", (long long)now);
    http.setReuse(false);
    http.setTimeout(20000);
    http.setConnectTimeout(10000);
    http.setUserAgent("CrowPanel-Meteo/1.0");
    if (!http.begin(client, url)) {
      strlcpy(err, "URL non valido", sizeof(err));
    } else {
      http.addHeader("Cache-Control", "no-cache");
      code = http.GET();
      if (code == 200) {
        PsramSink sink;
        int n = http.writeToStream(&sink);
        if (sink.oom) strlcpy(err, "memoria PSRAM esaurita", sizeof(err));
        else if (n < 0 || sink.len == 0) snprintf(err, sizeof(err), "download interrotto (%d)", n);
        else w = weather_parse(sink.buf, sink.len, err, sizeof(err));
      } else if (code < 0) {
        snprintf(err, sizeof(err), "%s", HTTPClient::errorToString(code).c_str());
      } else {
        snprintf(err, sizeof(err), "risposta HTTP %d", code);
      }
      http.end();
    }
  }
  portENTER_CRITICAL(&mux);
  st.lastTryMs = millis();
  st.httpCode = code;
  if (w) {
    if (pending) { WeatherData *old = pending; pending = w; portEXIT_CRITICAL(&mux); wd_free(old); portENTER_CRITICAL(&mux); }
    else pending = w;
    st.lastOkMs = millis();
    st.consecutiveFails = 0;
    st.okCount++;
    st.lastError[0] = 0;
  } else {
    st.consecutiveFails++;
    st.failCount++;
    strlcpy(st.lastError, err, sizeof(st.lastError));
  }
  portEXIT_CRITICAL(&mux);
  Serial.printf("[meteo] %s %s (heap int %u, psram %u)\n", w ? "OK" : "ERRORE", w ? "" : err,
                heap_caps_get_free_size(MALLOC_CAP_INTERNAL), heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
  return w != nullptr;
}

static void taskFn(void *) {
  uint32_t last = 0;
  bool first = true;
  for (;;) {
    // attende 60 s (o 15 s dopo un errore) oppure una richiesta esplicita
    uint32_t wait = first ? 0 : (st.consecutiveFails ? 15000 : 60000);
    uint32_t elapsed = millis() - last;
    if (!first && elapsed < wait) {
      if (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(wait - elapsed)) == 0) continue;
    }
    if (WiFi.status() != WL_CONNECTED) {
      first = true;  // appena torna la rete scarica subito
      ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(1000));
      continue;
    }
    first = false;
    last = millis();
    fetchOnce();
  }
}

void weather_start() {
  if (task) return;
  xTaskCreatePinnedToCore(taskFn, "meteo", 16384, nullptr, 1, &task, 0);
}

void weather_request_now() {
  if (task) xTaskNotifyGive(task);
}

WeatherData *weather_take_new() {
  portENTER_CRITICAL(&mux);
  WeatherData *w = pending;
  pending = nullptr;
  portEXIT_CRITICAL(&mux);
  return w;
}

WeatherStatus weather_status() {
  portENTER_CRITICAL(&mux);
  WeatherStatus s = st;
  portEXIT_CRITICAL(&mux);
  return s;
}
