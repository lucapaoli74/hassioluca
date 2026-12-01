// Simulatore su PC: stessa interfaccia del firmware, con dati reali, salva gli screenshot (PPM).
// Uso: ./sim meteo.json cartella_output
#include <lvgl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "../src/app.h"
#include "../src/board.h"
#include "../src/ui_common.h"
#include "../src/weather.h"
#include "WiFi.h"

// ---- sostituti di Arduino/ESP ----
static uint32_t sim_ms = 1000;
extern "C" uint32_t millis(void) { return sim_ms; }
extern "C" void delay(uint32_t ms) { sim_ms += ms; }
SerialStub Serial;
EspStub ESP;
WiFiStub WiFi;

// ---- sostituti della scheda ----
static bool touch_p = false;
static int touch_x = 0, touch_y = 0;
static uint32_t last_touch = 0;
void board_init() {}
void board_set_brightness(uint8_t) {}
bool board_touch_active() { return touch_p; }
uint32_t board_last_touch_ms() { return last_touch; }
void board_swallow_next_touch(bool) {}
const char *board_revision() { return "V3.0 (PCA9557)"; }

// ---- sostituti dell'app ----
WeatherData *g_wd = nullptr;
AppSettings g_set = {100, 15};
void app_save_settings() {}
void app_apply_brightness() {}
void app_preview_brightness(uint8_t) {}
bool app_wifi_connected() { return WiFi.status() == WL_CONNECTED; }
bool app_has_credentials() { return true; }
const char *app_wifi_ssid() { return "Casa-WiFi"; }
void app_wifi_connect(const char *, const char *, bool) {}
void app_wifi_forget() {}
void app_wifi_pause_reconnect(bool) {}
static WeatherStatus fake_status = {};
WeatherStatus weather_status() { return fake_status; }
void weather_request_now() {}

// ---- display ----
static uint16_t fb[SCREEN_W * SCREEN_H];
static void flush_cb(lv_disp_drv_t *d, const lv_area_t *a, lv_color_t *c) {
  for (int y = a->y1; y <= a->y2; y++)
    for (int x = a->x1; x <= a->x2; x++) fb[y * SCREEN_W + x] = (c++)->full;
  lv_disp_flush_ready(d);
}
static void touch_cb(lv_indev_drv_t *, lv_indev_data_t *d) {
  d->point.x = touch_x;
  d->point.y = touch_y;
  d->state = touch_p ? LV_INDEV_STATE_PR : LV_INDEV_STATE_REL;
}

static void run(int ms) {
  for (int t = 0; t < ms; t += 10) {
    sim_ms += 10;
    lv_timer_handler();
  }
}
static void tap(int x, int y) {
  touch_x = x; touch_y = y; touch_p = true; last_touch = sim_ms;
  run(80);
  touch_p = false;
  run(700);
}
static void swipe(int x0, int y0, int x1, int y1) {
  touch_p = true;
  for (int i = 0; i <= 20; i++) {
    touch_x = x0 + (x1 - x0) * i / 20;
    touch_y = y0 + (y1 - y0) * i / 20;
    run(20);
  }
  touch_p = false;
  run(900);
}
static void press_hold(int x, int y) {
  touch_x = x; touch_y = y; touch_p = true;
  run(150);
}
static void release() { touch_p = false; run(100); }

static const char *outdir;
static void shot(const char *name) {
  lv_refr_now(nullptr);
  char p[512];
  snprintf(p, sizeof(p), "%s/%s.ppm", outdir, name);
  FILE *f = fopen(p, "wb");
  fprintf(f, "P6 %d %d 255\n", SCREEN_W, SCREEN_H);
  for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
    uint16_t v = fb[i];
    uint8_t rgb[3] = {(uint8_t)(((v >> 11) & 31) * 255 / 31), (uint8_t)(((v >> 5) & 63) * 255 / 63), (uint8_t)((v & 31) * 255 / 31)};
    fwrite(rgb, 1, 3, f);
  }
  fclose(f);
  printf("screenshot %s\n", p);
}

static WeatherData *load(const char *path) {
  FILE *f = fopen(path, "rb");
  if (!f) { perror(path); exit(1); }
  std::vector<uint8_t> b;
  uint8_t tmp[65536];
  size_t n;
  while ((n = fread(tmp, 1, sizeof(tmp), f)) > 0) b.insert(b.end(), tmp, tmp + n);
  fclose(f);
  char err[64];
  WeatherData *w = weather_parse(b.data(), b.size(), err, sizeof(err));
  if (!w) { fprintf(stderr, "parse: %s\n", err); exit(1); }
  return w;
}

// centro del riquadro i della griglia
static void tile_xy(int i, int &x, int &y) {
  x = 16 + (i % 5) * 154 + 73;
  y = 58 + 178 + 4 + (i / 5) * 82 + 37;
}
static int tile_index(const char *key) {
  int k = 0;
  for (int i = 0; i < g_wd->nFields; i++) {
    if (!wd_cur(g_wd, g_wd->fields[i])) continue;
    if (!strcmp(g_wd->fields[i], key)) return k;
    k++;
  }
  return -1;
}
static void open_tile(const char *key) {
  int x, y;
  tile_xy(tile_index(key), x, y);
  tap(x, y);
}
static void period(int p) { tap(12 + 60 + p * 127, 85); }

int main(int argc, char **argv) {
  if (argc < 3) { fprintf(stderr, "uso: sim meteo.json outdir\n"); return 1; }
  outdir = argv[2];
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
  tzset();

  lv_init();
  static lv_disp_draw_buf_t db;
  static lv_color_t buf[SCREEN_W * 60];
  lv_disp_draw_buf_init(&db, buf, nullptr, SCREEN_W * 60);
  static lv_disp_drv_t dd;
  lv_disp_drv_init(&dd);
  dd.hor_res = SCREEN_W;
  dd.ver_res = SCREEN_H;
  dd.flush_cb = flush_cb;
  dd.draw_buf = &db;
  lv_disp_drv_register(&dd);
  static lv_indev_drv_t id;
  lv_indev_drv_init(&id);
  id.type = LV_INDEV_TYPE_POINTER;
  id.read_cb = touch_cb;
  lv_indev_drv_register(&id);

  bg_set_cond("partly");
  ui_main_create();
  ui_main_show();
  run(400);
  ui_main_tick();
  shot("00_avvio_senza_dati");

  g_wd = load(argv[1]);
  fake_status.lastOkMs = sim_ms;
  fake_status.okCount = 12;
  ui_main_update();
  ui_main_tick();
  run(1500);
  ui_main_tick();
  shot("01_principale");

  swipe(700, 300, 100, 300);
  shot("02_ultimi_giorni");
  swipe(100, 300, 700, 300);

  open_tile("temp");
  shot("03_temperatura_24h");
  press_hold(420, 300);
  shot("04_temperatura_24h_tocco");
  release();
  period(1);
  shot("05_temperatura_7g");
  period(2);
  press_hold(500, 300);
  shot("06_temperatura_30g");
  release();
  period(3);
  shot("07_temperatura_12m");
  tap(36, 32);

  open_tile("wind");
  press_hold(600, 300);
  shot("08_vento_24h");
  release();
  period(2);
  shot("09_vento_30g");
  tap(36, 32);

  open_tile("rain_day");
  press_hold(700, 380);
  shot("10_pioggia_24h");
  release();
  period(2);
  shot("11_pioggia_30g");
  tap(36, 32);

  open_tile("pressure");
  shot("12_pressione_24h");
  period(3);
  shot("13_pressione_12m");
  tap(36, 32);

  tap(764, 28);
  shot("14_impostazioni");
  tap(118, 183);
  run(600);
  shot("15_wifi_elenco");
  tap(400, 106);
  shot("16_wifi_password");

  // altre condizioni meteo
  const char *conds[] = {"sun", "partly", "cloudy", "rain", "storm", "snow", "fog", "wind"};
  ui_main_show();
  run(500);
  g_wd->night = false;
  for (int i = 0; i < 8; i++) {
    strcpy(g_wd->cond, conds[i]);
    ui_main_update();
    run(330 + i * 70);
    char nm[64];
    snprintf(nm, sizeof(nm), "2%d_cond_%s", i, conds[i]);
    shot(nm);
  }
  // rete assente
  WiFi.st = WL_DISCONNECTED;
  ui_main_tick();
  run(100);
  shot("30_nessuna_rete");
  return 0;
}
