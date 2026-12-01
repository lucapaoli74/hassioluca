#include "ui_common.h"
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <math.h>
#include <string.h>
#include "board.h"

lv_color_t hexc(uint32_t rgb) { return lv_color_hex(rgb); }

// Stessa scala della funzione tempColor() della pagina meteo.html
lv_color_t temp_color(float t) {
  static const struct { float t; uint8_t r, g, b; } st[] = {
      {-10, 90, 120, 255}, {0, 63, 168, 245}, {10, 34, 184, 168},
      {20, 255, 190, 85}, {30, 228, 87, 46}, {40, 170, 30, 60}};
  if (isnan(t)) return lv_color_white();
  if (t <= st[0].t) return lv_color_make(st[0].r, st[0].g, st[0].b);
  for (int i = 1; i < 6; i++) {
    if (t <= st[i].t) {
      float f = (t - st[i - 1].t) / (st[i].t - st[i - 1].t);
      return lv_color_make(st[i - 1].r + (st[i].r - st[i - 1].r) * f, st[i - 1].g + (st[i].g - st[i - 1].g) * f,
                           st[i - 1].b + (st[i].b - st[i - 1].b) * f);
    }
  }
  return lv_color_make(st[5].r, st[5].g, st[5].b);
}

struct KeyStyle { const char *key; uint32_t acc, g1, g2; const char *icon; };
// Colori ACC/GRAD della pagina web
static const KeyStyle KS[] = {
    {"temp", 0xe4572e, 0xff512f, 0xf09819, IC_THERMO},
    {"feels", 0xf08a4b, 0xff9966, 0xff5e62, IC_THERMO},
    {"temp_min", 0x2f7fd0, 0x36d1dc, 0x5b86e5, IC_THERMO_LOW},
    {"temp_max", 0xe4572e, 0xff512f, 0xdd2476, IC_THERMO_HIGH},
    {"humidity", 0x3fa8f5, 0x36d1dc, 0x5b86e5, IC_DROP},
    {"dewpt", 0x7ec8e3, 0x43cea2, 0x185a9d, IC_DROP},
    {"wind", 0x22b8a8, 0x11998e, 0x38ef7d, IC_WIND},
    {"gust", 0x16a085, 0x00b09b, 0x96c93d, IC_WIND},
    {"gust_max", 0x16a085, 0x00b09b, 0x96c93d, IC_WIND},
    {"winddir", 0x22b8a8, 0x0cebeb, 0x20a3b2, IC_COMPASS},
    {"winddir_text", 0x22b8a8, 0x0cebeb, 0x20a3b2, IC_COMPASS},
    {"pressure", 0x8e7cc3, 0x8e2de2, 0x4a00e0, IC_GAUGE},
    {"pressure_abs", 0x8e7cc3, 0x8e2de2, 0x4a00e0, IC_GAUGE},
    {"solar", 0xffb02e, 0xf7971e, 0xffd200, IC_SUN},
    {"uv", 0xa259d9, 0xda22ff, 0x9733ee, IC_GLASSES},
    {"rain_rate", 0x5a7fd6, 0x4776e6, 0x8e54e9, IC_SHOWERS},
    {"rain_week", 0x5a7fd6, 0x4776e6, 0x8e54e9, IC_CALENDAR},
    {"rain_month", 0x5a7fd6, 0x4776e6, 0x8e54e9, IC_CALENDAR},
    {"rain_year", 0x5a7fd6, 0x4776e6, 0x8e54e9, IC_CALENDAR},
};
static const KeyStyle *ks(const char *k) {
  for (auto &s : KS) if (!strcmp(s.key, k)) return &s;
  return nullptr;
}

lv_color_t key_accent(const char *k) {
  const KeyStyle *s = ks(k);
  if (s) return hexc(s->acc);
  if (!strncmp(k, "rain", 4)) return hexc(0x5a7fd6);
  return hexc(0x3fa8f5);
}
void key_grad(const char *k, lv_color_t *a, lv_color_t *b) {
  const KeyStyle *s = ks(k);
  if (s) { *a = hexc(s->g1); *b = hexc(s->g2); return; }
  if (!strncmp(k, "rain", 4)) { *a = hexc(0x4776e6); *b = hexc(0x8e54e9); return; }
  if (!strncmp(k, "temp", 4)) { *a = hexc(0xff512f); *b = hexc(0xf09819); return; }
  *a = hexc(0x4facfe); *b = hexc(0x00c6fb);
}
const char *key_icon(const char *k) {
  const KeyStyle *s = ks(k);
  if (s) return s->icon;
  if (!strncmp(k, "rain", 4)) return IC_RAIN;
  return IC_INFO;
}

const char *cond_text(const char *c) {
  if (!strcmp(c, "sun")) return "Sereno";
  if (!strcmp(c, "partly")) return "Poco nuvoloso";
  if (!strcmp(c, "cloudy")) return "Nuvoloso";
  if (!strcmp(c, "rain")) return "Pioggia";
  if (!strcmp(c, "storm")) return "Pioggia forte";
  if (!strcmp(c, "snow")) return "Neve";
  if (!strcmp(c, "fog")) return "Nebbia";
  if (!strcmp(c, "wind")) return "Vento forte";
  if (!strcmp(c, "night")) return "Sereno";
  return "";
}
bool cond_dark_cards(const char *c) { return !strcmp(c, "night") || !strcmp(c, "storm") || !strcmp(c, "rain"); }

void fmt_num(char *out, size_t n, float v, int dec) {
  if (isnan(v)) { strlcpy(out, "–", n); return; }
  snprintf(out, n, "%.*f", dec, v);
  if (!strcmp(out, "-0") || !strcmp(out, "-0.0") || !strcmp(out, "-0.00")) memmove(out, out + 1, strlen(out));
  for (char *p = out; *p; p++) if (*p == '.') *p = ',';
}
void fmt_hm(char *out, size_t n, int64_t ms) {
  time_t t = ms / 1000;
  struct tm tm;
  localtime_r(&t, &tm);
  snprintf(out, n, "%02d:%02d", tm.tm_hour, tm.tm_min);
}
static const char *WD_S[] = {"dom", "lun", "mar", "mer", "gio", "ven", "sab"};
static const char *WD_L[] = {"domenica", "lunedì", "martedì", "mercoledì", "giovedì", "venerdì", "sabato"};
static const char *MO_S[] = {"gen", "feb", "mar", "apr", "mag", "giu", "lug", "ago", "set", "ott", "nov", "dic"};
static const char *MO_L[] = {"gennaio", "febbraio", "marzo", "aprile", "maggio", "giugno",
                             "luglio", "agosto", "settembre", "ottobre", "novembre", "dicembre"};
const char *it_wday_short(int w) { return WD_S[(w % 7 + 7) % 7]; }
const char *it_wday_long(int w) { return WD_L[(w % 7 + 7) % 7]; }
const char *it_month_short(int m) { return MO_S[(m % 12 + 12) % 12]; }
const char *it_month_long(int m) { return MO_L[(m % 12 + 12) % 12]; }
bool time_valid() { return time(nullptr) > 1700000000; }
int64_t now_ms() {
  struct timeval tv;
  gettimeofday(&tv, nullptr);
  return (int64_t)tv.tv_sec * 1000 + tv.tv_usec / 1000;
}

// ---------------- sfondo ----------------
// Come body::before della pagina: linear-gradient(160deg, c1, c2 45%, c3)
// + bagliore radiale in alto a destra (hero::after).
struct CondPal { const char *c; uint32_t c1, c2, c3; };
static const CondPal PAL[] = {
    {"sun", 0xff6a00, 0xffb347, 0x00b4ff},   {"partly", 0xf9a03f, 0x4facfe, 0x00d2ff},
    {"cloudy", 0x5d7cb8, 0x8ea6d8, 0xc3cfe2}, {"rain", 0x1e3c72, 0x2a5298, 0x00b4db},
    {"storm", 0x141e30, 0x4b1d78, 0x243b55}, {"snow", 0x3f6fbf, 0x6fa4e8, 0xa9d4ff},
    {"fog", 0x55627e, 0x7f8ca6, 0xb4bfd0},    {"wind", 0x0f8b8d, 0x11998e, 0x38ef7d},
    {"night", 0x0f0c29, 0x302b63, 0x24243e},
};
static lv_img_dsc_t bg_dsc;
static uint16_t *bg_px = nullptr;
static char bg_cond[12] = "";

static void bg_render(const CondPal &p) {
  if (!bg_px) {
    bg_px = (uint16_t *)heap_caps_malloc(SCREEN_W * SCREEN_H * 2, MALLOC_CAP_SPIRAM);
    if (!bg_px) return;
    bg_dsc.header.always_zero = 0;
    bg_dsc.header.w = SCREEN_W;
    bg_dsc.header.h = SCREEN_H;
    bg_dsc.header.cf = LV_IMG_CF_TRUE_COLOR;
    bg_dsc.data_size = SCREEN_W * SCREEN_H * 2;
    bg_dsc.data = (const uint8_t *)bg_px;
  }
  float c[3][3] = {{(float)(p.c1 >> 16), (float)((p.c1 >> 8) & 255), (float)(p.c1 & 255)},
                   {(float)(p.c2 >> 16), (float)((p.c2 >> 8) & 255), (float)(p.c2 & 255)},
                   {(float)(p.c3 >> 16), (float)((p.c3 >> 8) & 255), (float)(p.c3 & 255)}};
  const float a = 160.0f * (float)M_PI / 180.0f;
  const float dx = sinf(a), dy = -cosf(a);  // direzione CSS (y verso il basso)
  const float L = fabsf(SCREEN_W * dx) + fabsf(SCREEN_H * dy);
  static const uint8_t bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  const float gx = SCREEN_W * 0.85f, gy = 0, gr = SCREEN_W * 0.55f;
  for (int y = 0; y < SCREEN_H; y++) {
    for (int x = 0; x < SCREEN_W; x++) {
      float t = ((x - SCREEN_W / 2.0f) * dx + (y - SCREEN_H / 2.0f) * dy) / L + 0.5f;
      if (t < 0) t = 0;
      if (t > 1) t = 1;
      float r, g, b;
      if (t < 0.45f) {
        float f = t / 0.45f;
        r = c[0][0] + (c[1][0] - c[0][0]) * f; g = c[0][1] + (c[1][1] - c[0][1]) * f; b = c[0][2] + (c[1][2] - c[0][2]) * f;
      } else {
        float f = (t - 0.45f) / 0.55f;
        r = c[1][0] + (c[2][0] - c[1][0]) * f; g = c[1][1] + (c[2][1] - c[1][1]) * f; b = c[1][2] + (c[2][2] - c[1][2]) * f;
      }
      float d = sqrtf((x - gx) * (x - gx) + (y - gy) * (y - gy)) / gr;
      if (d < 1) {
        float k = 0.20f * (1 - d);
        r += (255 - r) * k; g += (255 - g) * k; b += (255 - b) * k;
      }
      float th = (bayer[y & 3][x & 3] + 0.5f) / 16.0f;  // dithering per evitare le bande in RGB565
      int R = (int)(r / 8.0f + th), G = (int)(g / 4.0f + th), B = (int)(b / 8.0f + th);
      if (R > 31) R = 31;
      if (G > 63) G = 63;
      if (B > 31) B = 31;
      bg_px[y * SCREEN_W + x] = (R << 11) | (G << 5) | B;
    }
  }
}

const lv_img_dsc_t *bg_image() {
  if (!bg_px) bg_set_cond("partly");
  return &bg_dsc;
}

void bg_set_cond(const char *cond) {
  const CondPal *p = &PAL[1];
  for (auto &x : PAL) if (!strcmp(x.c, cond)) p = &x;
  if (bg_px && !strcmp(bg_cond, p->c)) return;
  strlcpy(bg_cond, p->c, sizeof(bg_cond));
  bg_render(*p);
  lv_obj_invalidate(lv_scr_act());
}

lv_obj_t *bg_attach(lv_obj_t *scr) {
  lv_obj_t *img = lv_img_create(scr);
  lv_img_set_src(img, bg_image());
  lv_obj_set_pos(img, 0, 0);
  lv_obj_clear_flag(img, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_bg_color(scr, hexc(0x302b63), 0);
  return img;
}

lv_obj_t *make_glass(lv_obj_t *parent, bool dark) {
  lv_obj_t *o = lv_obj_create(parent);
  lv_obj_remove_style_all(o);
  lv_obj_set_style_radius(o, 18, 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  if (dark) {
    lv_obj_set_style_bg_color(o, hexc(0x10162a), 0);
    lv_obj_set_style_bg_opa(o, 150, 0);
    lv_obj_set_style_border_color(o, lv_color_white(), 0);
    lv_obj_set_style_border_opa(o, 30, 0);
  } else {
    lv_obj_set_style_bg_color(o, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(o, 36, 0);
    lv_obj_set_style_border_color(o, lv_color_white(), 0);
    lv_obj_set_style_border_opa(o, 72, 0);
  }
  lv_obj_set_style_border_width(o, 1, 0);
  lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
  return o;
}

lv_obj_t *make_round_btn(lv_obj_t *parent, const char *icon, lv_event_cb_t cb, void *ud) {
  lv_obj_t *b = lv_btn_create(parent);
  lv_obj_remove_style_all(b);
  lv_obj_set_size(b, 48, 48);
  lv_obj_set_style_radius(b, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(b, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(b, 56, 0);
  lv_obj_set_style_bg_opa(b, 120, LV_STATE_PRESSED);
  lv_obj_set_style_border_color(b, lv_color_white(), 0);
  lv_obj_set_style_border_opa(b, 60, 0);
  lv_obj_set_style_border_width(b, 1, 0);
  lv_obj_set_ext_click_area(b, 10);
  lv_obj_t *l = lv_label_create(b);
  lv_label_set_text(l, icon);
  style_label(l, &f_icon20, lv_color_white());
  lv_obj_center(l);
  if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, ud);
  return b;
}

void style_label(lv_obj_t *l, const lv_font_t *f, lv_color_t c) {
  lv_obj_set_style_text_font(l, f, 0);
  lv_obj_set_style_text_color(l, c, 0);
}
