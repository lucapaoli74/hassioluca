// Schermata grafico: 24 ore / 7 giorni / 30 giorni / 12 mesi, con lettura del punto toccato.
#include <Arduino.h>
#include <math.h>
#include "app.h"
#include "board.h"
#include "ui_common.h"

enum Grp { G_TEMP, G_HUM, G_WIND, G_PRES, G_SOLAR, G_RAIN };
enum Kind { K_LINE, K_BAND, K_BARS };
enum Period { P_24H, P_7D, P_30D, P_12M };
enum XFmt { X_LOCAL_TIME, X_HOUR_BAR, X_DAY, X_MONTH };

struct Model {
  int n;
  int64_t *t;
  float *a, *b;
  Kind kind;
  bool byIndex;
  XFmt xfmt;
  char nameA[32], nameB[32];
  lv_color_t colA, colB, fill;
  bool hasB;
  char empty[120];
};

static lv_obj_t *scr = nullptr, *lbl_title, *lbl_now, *lbl_stats, *btnm, *card, *chart;
static char curKey[24] = "temp";
static Grp grp = G_TEMP;
static int period = P_24H;
static Model M = {};
static int sel = -1;

static Grp group_of(const char *k) {
  if (!strncmp(k, "rain", 4)) return G_RAIN;
  if (!strcmp(k, "humidity")) return G_HUM;
  if (!strncmp(k, "wind", 4) || !strncmp(k, "gust", 4)) return G_WIND;
  if (!strncmp(k, "pressure", 8)) return G_PRES;
  if (!strcmp(k, "solar") || !strcmp(k, "uv")) return G_SOLAR;
  return G_TEMP;
}
static const char *grp_title(Grp g) {
  static const char *T[] = {"Temperatura", "Umidità", "Vento e raffiche", "Pressione", "Radiazione solare", "Pioggia"};
  return T[g];
}
static const char *grp_unit(Grp g) {
  static const char *U[] = {"°C", "%", "km/h", "hPa", "W/m²", "mm"};
  return U[g];
}
static int grp_dec(Grp g) {
  static const int D[] = {1, 0, 1, 1, 0, 1};
  return D[g];
}

// ---------------- modello dati ----------------
static void model_free() {
  if (M.t) lv_mem_free(M.t);
  if (M.a) lv_mem_free(M.a);
  if (M.b) lv_mem_free(M.b);
  memset(&M, 0, sizeof(M));
}
static void model_alloc(int n) {
  M.t = (int64_t *)lv_mem_alloc(sizeof(int64_t) * (n > 0 ? n : 1));
  M.a = (float *)lv_mem_alloc(sizeof(float) * (n > 0 ? n : 1));
  M.b = (float *)lv_mem_alloc(sizeof(float) * (n > 0 ? n : 1));
  for (int i = 0; i < n; i++) M.a[i] = M.b[i] = NAN;
}

static int64_t days_from_civil(int y, unsigned m, unsigned d) {
  y -= m <= 2;
  const int64_t era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned)(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (int64_t)doe - 719468;
}
static int64_t date_ms(int y, int m, int d) { return (days_from_civil(y, m, d) * 86400 + 12 * 3600) * 1000LL; }

static float fmin_nan(float a, float b) { return isnan(a) ? b : isnan(b) ? a : fminf(a, b); }
static float fmax_nan(float a, float b) { return isnan(a) ? b : isnan(b) ? a : fmaxf(a, b); }
static float fadd_nan(float a, float b) { return isnan(a) ? b : isnan(b) ? a : a + b; }

static void set_names(const char *a, const char *b) {
  strlcpy(M.nameA, a, sizeof(M.nameA));
  strlcpy(M.nameB, b ? b : "", sizeof(M.nameB));
  M.hasB = b != nullptr;
}

static void build_from_series(const TimeSeries &s) {
  model_alloc(s.n);
  M.n = s.n;
  M.kind = K_LINE;
  M.byIndex = false;
  M.xfmt = X_LOCAL_TIME;
  SeriesId ia = S_TEMP;
  switch (grp) {
    case G_TEMP: ia = S_TEMP; set_names("Temperatura", nullptr); M.colA = hexc(0xff8a5b); break;
    case G_HUM: ia = S_HUM; set_names("Umidità", nullptr); M.colA = hexc(0x4fc3ff); break;
    case G_WIND: ia = S_WIND; set_names("Vento", "Raffica"); M.colA = hexc(0x2ee6c4); M.colB = hexc(0xc3f07a); break;
    case G_PRES: ia = S_PRES; set_names("Pressione", nullptr); M.colA = hexc(0xb9a4ff); break;
    case G_SOLAR: ia = S_SOLAR; set_names("Radiazione solare", nullptr); M.colA = hexc(0xffc845); break;
    default: break;
  }
  M.fill = M.colA;
  for (int i = 0; i < s.n; i++) {
    M.t[i] = s.t[i];
    M.a[i] = s.v[ia] ? s.v[ia][i] : NAN;
    if (M.hasB) M.b[i] = s.v[S_GUST] ? s.v[S_GUST][i] : NAN;
  }
  if (s.n == 0) snprintf(M.empty, sizeof(M.empty), "Nessun dato per questo periodo.");
}

static void build_days(int count) {
  const WeatherData *w = g_wd;
  int n = w->nDays < count ? w->nDays : count;
  int start = w->nDays - n;
  model_alloc(n);
  M.n = n;
  M.byIndex = true;
  M.xfmt = X_DAY;
  for (int i = 0; i < n; i++) {
    const DayRec &r = w->days[start + i];
    M.t[i] = date_ms(r.y, r.m, r.d);
    switch (grp) {
      case G_TEMP: M.a[i] = r.tmin; M.b[i] = r.tmax; break;
      case G_HUM: M.a[i] = r.hmin; M.b[i] = r.hmax; break;
      case G_WIND: M.a[i] = r.gust; break;
      case G_RAIN: M.a[i] = r.rain; break;
      default: break;
    }
  }
}

static void build_months() {
  const WeatherData *w = g_wd;
  model_alloc(12);
  if (w->nDays == 0) return;
  const DayRec &last = w->days[w->nDays - 1];
  int ym_last = last.y * 12 + (last.m - 1);
  for (int i = 0; i < 12; i++) {
    int ym = ym_last - 11 + i;
    M.t[i] = date_ms(ym / 12, ym % 12 + 1, 15);
  }
  bool any[12] = {};
  for (int k = 0; k < w->nDays; k++) {
    const DayRec &r = w->days[k];
    int idx = r.y * 12 + (r.m - 1) - (ym_last - 11);
    if (idx < 0 || idx > 11) continue;
    any[idx] = true;
    switch (grp) {
      case G_TEMP: M.a[idx] = fmin_nan(M.a[idx], r.tmin); M.b[idx] = fmax_nan(M.b[idx], r.tmax); break;
      case G_HUM: M.a[idx] = fmin_nan(M.a[idx], r.hmin); M.b[idx] = fmax_nan(M.b[idx], r.hmax); break;
      case G_WIND: M.a[idx] = fmax_nan(M.a[idx], r.gust); break;
      case G_RAIN: M.a[idx] = fadd_nan(M.a[idx], r.rain); break;
      default: break;
    }
  }
  // parti dal primo mese con dati
  int first = 0;
  while (first < 12 && !any[first]) first++;
  if (first > 0 && first < 12) {
    memmove(M.t, M.t + first, sizeof(int64_t) * (12 - first));
    memmove(M.a, M.a + first, sizeof(float) * (12 - first));
    memmove(M.b, M.b + first, sizeof(float) * (12 - first));
  }
  M.n = 12 - first;
  M.byIndex = true;
  M.xfmt = X_MONTH;
}

static void build_model() {
  model_free();
  sel = -1;
  const WeatherData *w = g_wd;
  if (!w) { snprintf(M.empty, sizeof(M.empty), "In attesa dei dati della stazione…"); return; }
  bool longPeriod = period == P_30D || period == P_12M;

  if (grp == G_RAIN) {
    M.kind = K_BARS;
    set_names(period == P_24H ? "Pioggia per ora" : period == P_12M ? "Pioggia per mese" : "Pioggia per giorno", nullptr);
    if (period == P_24H) {
      model_alloc(w->nRain24);
      M.n = w->nRain24;
      for (int i = 0; i < M.n; i++) { M.t[i] = w->rainT[i]; M.a[i] = w->rainV[i]; }
      M.byIndex = true;
      M.xfmt = X_HOUR_BAR;
    } else if (period == P_12M) {
      build_months();
    } else {
      build_days(period == P_7D ? 7 : 30);
    }
    M.kind = K_BARS;
    M.colA = hexc(0x7c8cff);
    M.fill = M.colA;
  } else if (!longPeriod) {
    build_from_series(period == P_24H ? w->day : w->week);
  } else {
    if (grp == G_PRES || grp == G_SOLAR) {
      snprintf(M.empty, sizeof(M.empty), "Il riepilogo giornaliero della stazione non contiene la %s.\nUsa 24 ore o 7 giorni.",
               grp == G_PRES ? "pressione" : "radiazione solare");
      return;
    }
    if (period == P_12M) build_months();
    else build_days(30);
    if (grp == G_TEMP || grp == G_HUM) {
      M.kind = K_BAND;
      set_names("Minima", "Massima");
      if (grp == G_TEMP) { M.colA = hexc(0x5fb0ff); M.colB = hexc(0xff6b4a); M.fill = hexc(0xffb347); }
      else { M.colA = hexc(0x7ec8e3); M.colB = hexc(0x3f8cff); M.fill = hexc(0x36d1dc); }
    } else {  // vento: raffica massima
      M.kind = K_BARS;
      set_names(period == P_12M ? "Raffica max del mese" : "Raffica max del giorno", nullptr);
      M.colA = hexc(0x2ee6c4);
      M.fill = M.colA;
    }
  }
  int valid = 0;
  for (int i = 0; i < M.n; i++) if (!isnan(M.a[i]) || (M.hasB && !isnan(M.b[i]))) valid++;
  if (!valid && !M.empty[0]) snprintf(M.empty, sizeof(M.empty), "Nessun dato per questo periodo.");
}

// ---------------- disegno ----------------
#define PAD_L 58
#define PAD_R 18
#define PAD_T 40
#define PAD_B 34

struct Geo {
  lv_coord_t x1, y1, x2, y2;  // area del grafico
  float ymin, ymax, step;
  int64_t t0, t1;
};
static Geo G;

static float nice_step(float range, int target) {
  if (range <= 0) range = 1;
  float raw = range / target;
  float mag = powf(10, floorf(log10f(raw)));
  float r = raw / mag;
  float s = r < 1.5f ? 1 : r < 3 ? 2 : r < 7 ? 5 : 10;
  return s * mag;
}

static void compute_geo(const lv_area_t &a) {
  G.x1 = a.x1 + PAD_L;
  G.x2 = a.x2 - PAD_R;
  G.y1 = a.y1 + PAD_T;
  G.y2 = a.y2 - PAD_B;
  float mn = NAN, mx = NAN;
  for (int i = 0; i < M.n; i++) {
    mn = fmin_nan(mn, M.a[i]); mx = fmax_nan(mx, M.a[i]);
    if (M.hasB) { mn = fmin_nan(mn, M.b[i]); mx = fmax_nan(mx, M.b[i]); }
  }
  if (isnan(mn)) { mn = 0; mx = 1; }
  if (M.kind == K_BARS || grp == G_SOLAR) { mn = 0; if (mx < (grp == G_RAIN ? 1.0f : 5.0f)) mx = grp == G_RAIN ? 1.0f : 5.0f; }
  if (mx - mn < 1e-3f) { mn -= 1; mx += 1; }
  G.step = nice_step(mx - mn, 4);
  G.ymin = floorf(mn / G.step) * G.step;
  G.ymax = ceilf(mx / G.step) * G.step;
  if (G.ymax <= G.ymin) G.ymax = G.ymin + G.step;
  G.t0 = M.n ? M.t[0] : 0;
  G.t1 = M.n ? M.t[M.n - 1] : 1;
  if (G.t1 <= G.t0) G.t1 = G.t0 + 1;
}
static float Y(float v) { return G.y2 - (v - G.ymin) / (G.ymax - G.ymin) * (G.y2 - G.y1); }
static float slotW() { return (float)(G.x2 - G.x1) / (M.n > 0 ? M.n : 1); }
static float X(int i) {
  if (M.byIndex) return G.x1 + slotW() * (i + 0.5f);
  return G.x1 + (float)(M.t[i] - G.t0) / (float)(G.t1 - G.t0) * (G.x2 - G.x1);
}

static void d_line(lv_draw_ctx_t *ctx, float x1, float y1, float x2, float y2, int w, lv_color_t c, lv_opa_t o) {
  lv_draw_line_dsc_t d;
  lv_draw_line_dsc_init(&d);
  d.color = c; d.width = w; d.opa = o; d.round_start = 1; d.round_end = 1;
  lv_point_t p1 = {(lv_coord_t)lroundf(x1), (lv_coord_t)lroundf(y1)}, p2 = {(lv_coord_t)lroundf(x2), (lv_coord_t)lroundf(y2)};
  lv_draw_line(ctx, &d, &p1, &p2);
}
static void d_rect(lv_draw_ctx_t *ctx, float x1, float y1, float x2, float y2, lv_color_t c, lv_opa_t o, int rad = 0) {
  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.bg_color = c; d.bg_opa = o; d.radius = rad;
  if (y2 < y1) { float t = y1; y1 = y2; y2 = t; }
  lv_area_t a = {(lv_coord_t)lroundf(x1), (lv_coord_t)lroundf(y1), (lv_coord_t)lroundf(x2), (lv_coord_t)lroundf(y2)};
  lv_draw_rect(ctx, &d, &a);
}
static void d_text(lv_draw_ctx_t *ctx, int x, int y, int w, const char *txt, const lv_font_t *f, lv_color_t c,
                   lv_text_align_t al = LV_TEXT_ALIGN_LEFT, lv_opa_t o = LV_OPA_COVER) {
  lv_draw_label_dsc_t d;
  lv_draw_label_dsc_init(&d);
  d.font = f; d.color = c; d.align = al; d.opa = o;
  lv_area_t a = {(lv_coord_t)x, (lv_coord_t)y, (lv_coord_t)(x + w), (lv_coord_t)(y + lv_font_get_line_height(f))};
  lv_draw_label(ctx, &d, &a, txt, nullptr);
}

static void fmt_x(char *out, size_t n, int i, bool longForm) {
  int64_t ms = M.t[i];
  time_t t = ms / 1000;
  struct tm tm;
  if (M.xfmt == X_DAY || M.xfmt == X_MONTH) gmtime_r(&t, &tm);
  else localtime_r(&t, &tm);
  switch (M.xfmt) {
    case X_LOCAL_TIME:
      if (longForm) snprintf(out, n, "%s %d %s, %02d:%02d", it_wday_short(tm.tm_wday), tm.tm_mday, it_month_short(tm.tm_mon), tm.tm_hour, tm.tm_min);
      else snprintf(out, n, "%02d:%02d", tm.tm_hour, tm.tm_min);
      break;
    case X_HOUR_BAR:
      if (longForm) snprintf(out, n, "%s %d %s, %02d:00–%02d:00", it_wday_short(tm.tm_wday), tm.tm_mday, it_month_short(tm.tm_mon), tm.tm_hour, (tm.tm_hour + 1) % 24);
      else snprintf(out, n, "%02d:00", tm.tm_hour);
      break;
    case X_DAY:
      if (longForm) snprintf(out, n, "%s %d %s %d", it_wday_short(tm.tm_wday), tm.tm_mday, it_month_short(tm.tm_mon), tm.tm_year + 1900);
      else if (M.n <= 8) snprintf(out, n, "%s %d", it_wday_short(tm.tm_wday), tm.tm_mday);
      else snprintf(out, n, "%d/%d", tm.tm_mday, tm.tm_mon + 1);
      break;
    case X_MONTH:
      if (longForm) snprintf(out, n, "%s %d", it_month_long(tm.tm_mon), tm.tm_year + 1900);
      else snprintf(out, n, "%s", it_month_short(tm.tm_mon));
      break;
  }
}

static void draw_x_axis(lv_draw_ctx_t *ctx) {
  lv_color_t lc = lv_color_white();
  char b[32];
  if (M.byIndex) {
    int k = 1;
    while (M.n / k > 9) k++;
    for (int i = 0; i < M.n; i += k) {
      fmt_x(b, sizeof(b), i, false);
      int x = (int)X(i);
      d_text(ctx, x - 40, G.y2 + 8, 80, b, &f_med14, lc, LV_TEXT_ALIGN_CENTER, 190);
    }
    return;
  }
  // asse temporale: ogni 3 ore (24 h) o ogni mezzanotte (7 giorni)
  bool week = period == P_7D;
  time_t t = G.t0 / 1000;
  struct tm tm;
  localtime_r(&t, &tm);
  tm.tm_min = 0; tm.tm_sec = 0;
  if (week) { tm.tm_hour = 0; tm.tm_mday += 1; }
  else { tm.tm_hour = (tm.tm_hour / 3 + 1) * 3; }
  tm.tm_isdst = -1;
  for (int guard = 0; guard < 20; guard++) {
    time_t tt = mktime(&tm);
    int64_t ms = (int64_t)tt * 1000;
    if (ms > G.t1) break;
    float x = G.x1 + (float)(ms - G.t0) / (float)(G.t1 - G.t0) * (G.x2 - G.x1);
    struct tm lt;
    localtime_r(&tt, &lt);
    if (week) snprintf(b, sizeof(b), "%s %d", it_wday_short(lt.tm_wday), lt.tm_mday);
    else snprintf(b, sizeof(b), "%02d:00", lt.tm_hour);
    d_line(ctx, x, G.y1, x, G.y2, 1, lc, 22);
    d_text(ctx, (int)x - 40, G.y2 + 8, 80, b, &f_med14, lc, LV_TEXT_ALIGN_CENTER, 190);
    if (week) tm.tm_mday += 1;
    else tm.tm_hour += 3;
    tm.tm_isdst = -1;
  }
}

static void draw_y_axis(lv_draw_ctx_t *ctx, const lv_area_t &a) {
  int dec = G.step < 0.1f ? 2 : G.step < 1 ? 1 : 0;
  char b[24];
  for (float v = G.ymin; v <= G.ymax + G.step * 0.01f; v += G.step) {
    float y = Y(v);
    d_line(ctx, G.x1, y, G.x2, y, 1, lv_color_white(), 34);
    fmt_num(b, sizeof(b), v, dec);
    d_text(ctx, a.x1 + 4, (int)y - 9, PAD_L - 12, b, &f_med14, lv_color_white(), LV_TEXT_ALIGN_RIGHT, 190);
  }
  d_text(ctx, a.x1 + 4, a.y1 + 12, PAD_L, grp_unit(grp), &f_med14, lv_color_white(), LV_TEXT_ALIGN_LEFT, 150);
}

// riempimento a colonne verticali tra due curve (o fino al fondo)
static void fill_between(lv_draw_ctx_t *ctx, float xa, float ya1, float yb1, float xb, float ya2, float yb2, lv_color_t c, lv_opa_t o) {
  int x0 = (int)lroundf(xa), x1 = (int)lroundf(xb);
  if (x1 <= x0) return;
  for (int x = x0; x < x1; x += 2) {
    float f = (x - xa) / (xb - xa);
    float top = ya1 + (ya2 - ya1) * f, bot = yb1 + (yb2 - yb1) * f;
    int xe = x + 1 < x1 ? x + 1 : x1 - 1;  // non sovrapporre la colonna del segmento successivo
    d_rect(ctx, x, top, xe, bot, c, o);
  }
}

static bool gap_between(int i, int j) {
  if (M.byIndex) return false;
  int64_t dt = M.t[j] - M.t[i];
  int64_t typical = (G.t1 - G.t0) / (M.n > 1 ? M.n - 1 : 1);
  return dt > typical * 4 + 60000;
}

static void draw_series(lv_draw_ctx_t *ctx) {
  if (M.kind == K_BARS) {
    float sw = slotW();
    float bw = sw * 0.68f;
    if (bw < 2) bw = 2;
    for (int i = 0; i < M.n; i++) {
      if (isnan(M.a[i])) continue;
      float x = X(i);
      float y = Y(M.a[i]);
      if (G.y2 - y < 2 && M.a[i] > 0) y = G.y2 - 2;
      d_rect(ctx, x - bw / 2, y, x + bw / 2, G.y2, i == sel ? lv_color_white() : M.colA, M.a[i] > 0 ? 235 : 60,
             bw > 8 ? 4 : 1);
    }
    return;
  }
  if (M.kind == K_BAND) {
    for (int i = 0; i + 1 < M.n; i++) {
      if (isnan(M.a[i]) || isnan(M.a[i + 1]) || isnan(M.b[i]) || isnan(M.b[i + 1])) continue;
      fill_between(ctx, X(i), Y(M.b[i]), Y(M.a[i]), X(i + 1), Y(M.b[i + 1]), Y(M.a[i + 1]), M.fill, 80);
    }
  } else {
    for (int i = 0; i + 1 < M.n; i++) {
      if (isnan(M.a[i]) || isnan(M.a[i + 1]) || gap_between(i, i + 1)) continue;
      fill_between(ctx, X(i), Y(M.a[i]), G.y2, X(i + 1), Y(M.a[i + 1]), G.y2, M.fill, 48);
    }
  }
  // linee: prima la B (raffica / massima), poi la A
  for (int pass = 0; pass < 2; pass++) {
    float *v = pass == 0 ? M.b : M.a;
    if (pass == 0 && !M.hasB) continue;
    lv_color_t c = pass == 0 ? M.colB : M.colA;
    int w = (pass == 0 && M.kind == K_LINE) ? 2 : 3;
    for (int i = 0; i + 1 < M.n; i++) {
      if (isnan(v[i]) || isnan(v[i + 1]) || gap_between(i, i + 1)) continue;
      d_line(ctx, X(i), Y(v[i]), X(i + 1), Y(v[i + 1]), w, c, LV_OPA_COVER);
    }
    if (M.byIndex && M.n <= 40)  // punti sui grafici giornalieri/mensili
      for (int i = 0; i < M.n; i++) if (!isnan(v[i])) {
        lv_draw_rect_dsc_t d; lv_draw_rect_dsc_init(&d);
        d.radius = LV_RADIUS_CIRCLE; d.bg_color = c;
        lv_area_t ar = {(lv_coord_t)(X(i) - 3), (lv_coord_t)(Y(v[i]) - 3), (lv_coord_t)(X(i) + 3), (lv_coord_t)(Y(v[i]) + 3)};
        lv_draw_rect(ctx, &d, &ar);
      }
  }
}

static void draw_legend(lv_draw_ctx_t *ctx, const lv_area_t &a) {
  int x = G.x1;
  for (int k = 0; k < (M.hasB ? 2 : 1); k++) {
    lv_color_t c = k == 0 ? M.colA : M.colB;
    const char *nm = k == 0 ? M.nameA : M.nameB;
    d_rect(ctx, x, a.y1 + 16, x + 16, a.y1 + 22, c, LV_OPA_COVER, 3);
    lv_point_t sz;
    lv_txt_get_size(&sz, nm, &f_med14, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    d_text(ctx, x + 22, a.y1 + 10, sz.x + 4, nm, &f_med14, lv_color_white());
    x += 22 + sz.x + 24;
  }
  d_text(ctx, a.x2 - 320, a.y1 + 10, 300, "Tocca il grafico per leggere i valori", &f_med14, lv_color_white(),
         LV_TEXT_ALIGN_RIGHT, 140);
}

static void draw_tooltip(lv_draw_ctx_t *ctx, const lv_area_t &a) {
  if (sel < 0 || sel >= M.n) return;
  float x = X(sel);
  d_line(ctx, x, G.y1, x, G.y2, 2, lv_color_white(), 150);
  char l1[64] = "", l2[64] = "", l3[64] = "", v[24];
  const char *u = grp_unit(grp);
  int dec = grp_dec(grp);
  for (int k = 0; k < (M.hasB ? 2 : 1); k++) {
    float val = k == 0 ? M.a[sel] : M.b[sel];
    if (!isnan(val) && M.kind != K_BARS) {
      lv_color_t c = k == 0 ? M.colA : M.colB;
      lv_draw_rect_dsc_t d; lv_draw_rect_dsc_init(&d);
      d.radius = LV_RADIUS_CIRCLE; d.bg_color = c; d.border_color = lv_color_white(); d.border_width = 2;
      lv_area_t ar = {(lv_coord_t)(x - 6), (lv_coord_t)(Y(val) - 6), (lv_coord_t)(x + 6), (lv_coord_t)(Y(val) + 6)};
      lv_draw_rect(ctx, &d, &ar);
    }
    fmt_num(v, sizeof(v), val, dec);
    snprintf(k == 0 ? l1 : l2, 64, "%s: %s %s", k == 0 ? M.nameA : M.nameB, v, u);
  }
  fmt_x(l3, sizeof(l3), sel, true);
  const char *lines[3] = {l1, M.hasB ? l2 : l3, M.hasB ? l3 : ""};
  int nl = M.hasB ? 3 : 2;
  int w = 0;
  for (int i = 0; i < nl; i++) {
    lv_point_t sz;
    lv_txt_get_size(&sz, lines[i], i == nl - 1 ? &f_med14 : &f_semi18, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    if (sz.x > w) w = sz.x;
  }
  w += 24;
  int h = nl * 22 + 16;
  int bx = (int)x + 14;
  if (bx + w > a.x2 - 4) bx = (int)x - 14 - w;
  int by = G.y1 + 4;
  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.radius = 12; d.bg_color = hexc(0x0b1022); d.bg_opa = 225;
  d.border_color = lv_color_white(); d.border_opa = 60; d.border_width = 1;
  lv_area_t ar = {(lv_coord_t)bx, (lv_coord_t)by, (lv_coord_t)(bx + w), (lv_coord_t)(by + h)};
  lv_draw_rect(ctx, &d, &ar);
  for (int i = 0; i < nl; i++) {
    bool last = i == nl - 1;
    lv_color_t c = last ? hexc(0xa8b6cc) : (i == 0 ? M.colA : M.colB);
    if (!last) c = lv_color_lighten(c, 60);
    d_text(ctx, bx + 12, by + 8 + i * 22, w - 16, lines[i], last ? &f_med14 : &f_semi18, c);
  }
}

static void chart_draw_cb(lv_event_t *e) {
  lv_obj_t *o = lv_event_get_target(e);
  lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
  lv_area_t a;
  lv_obj_get_coords(o, &a);
  if (M.empty[0] || M.n == 0) {
    d_text(ctx, a.x1 + 40, (a.y1 + a.y2) / 2 - 22, lv_area_get_width(&a) - 80,
           M.empty[0] ? M.empty : "Nessun dato per questo periodo.", &f_semi18, lv_color_white(), LV_TEXT_ALIGN_CENTER, 220);
    return;
  }
  compute_geo(a);
  draw_y_axis(ctx, a);
  draw_x_axis(ctx);
  draw_series(ctx);
  draw_legend(ctx, a);
  draw_tooltip(ctx, a);
}

static void chart_touch_cb(lv_event_t *e) {
  if (M.n == 0 || M.empty[0]) return;
  lv_point_t p;
  lv_indev_get_point(lv_indev_get_act(), &p);
  lv_area_t a;
  lv_obj_get_coords(chart, &a);
  compute_geo(a);
  int best = -1;
  if (M.byIndex) {
    best = (int)floorf((p.x - G.x1) / slotW());
    if (best < 0) best = 0;
    if (best >= M.n) best = M.n - 1;
  } else {
    float bd = 1e9;
    for (int i = 0; i < M.n; i++) {
      if (isnan(M.a[i]) && (!M.hasB || isnan(M.b[i]))) continue;
      float d = fabsf(X(i) - p.x);
      if (d < bd) { bd = d; best = i; }
    }
  }
  if (best != sel) {
    sel = best;
    lv_obj_invalidate(chart);
  }
}

// ---------------- intestazione ----------------
static void update_header() {
  lv_label_set_text(lbl_title, grp_title(grp));
  char b[160];
  const CurItem *c = wd_cur(g_wd, curKey);
  if (c) {
    if (grp == G_WIND) {
      const CurItem *g = wd_cur(g_wd, "gust"), *d = wd_cur(g_wd, "winddir_text");
      bool showG = g && strcmp(curKey, "gust");
      snprintf(b, sizeof(b), "Adesso: %s %s%s%s%s%s", c->l, c->t, showG ? " · raffica " : "", showG ? g->t : "",
               d ? " · da " : "", d ? d->t : "");
    } else {
      snprintf(b, sizeof(b), "Adesso: %s %s", c->l, c->t);
    }
  } else {
    snprintf(b, sizeof(b), " ");
  }
  lv_label_set_text(lbl_now, b);

  // statistiche del periodo
  b[0] = 0;
  if (M.n && !M.empty[0]) {
    char x[24], y[24];
    const char *u = grp_unit(grp);
    int dec = grp_dec(grp);
    if (M.kind == K_BARS && grp == G_RAIN) {
      float s = 0;
      for (int i = 0; i < M.n; i++) if (!isnan(M.a[i])) s += M.a[i];
      fmt_num(x, sizeof(x), s, 1);
      snprintf(b, sizeof(b), "Totale  #ffffff %s mm#", x);
    } else {
      float mn = NAN, mx = NAN;
      for (int i = 0; i < M.n; i++) {
        mn = fmin_nan(mn, M.a[i]);
        mx = fmax_nan(mx, M.hasB ? M.b[i] : M.a[i]);
        if (!M.hasB) mx = fmax_nan(mx, M.a[i]);
      }
      fmt_num(x, sizeof(x), mn, dec);
      fmt_num(y, sizeof(y), mx, dec);
      snprintf(b, sizeof(b), "#7fc4ff " IC_CARET_DOWN "# #ffffff %s %s#    #ffb27a " IC_CARET_UP "# #ffffff %s %s#", x, u, y, u);
    }
  }
  lv_label_set_text(lbl_stats, b);
}

static void refresh() {
  build_model();
  update_header();
  lv_obj_invalidate(chart);
}

static void back_cb(lv_event_t *) {
  ui_main_show();
}
static void period_cb(lv_event_t *e) {
  uint16_t id = lv_btnmatrix_get_selected_btn(btnm);
  if (id == LV_BTNMATRIX_BTN_NONE || id > 3) return;
  period = id;
  refresh();
}

static void create() {
  scr = lv_obj_create(nullptr);
  lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
  bg_attach(scr);
  lv_obj_t *back = make_round_btn(scr, IC_BACK, back_cb, nullptr);
  lv_obj_set_pos(back, 12, 8);
  lbl_title = lv_label_create(scr);
  style_label(lbl_title, &f_bold24, lv_color_white());
  lv_obj_set_pos(lbl_title, 74, 6);
  lbl_now = lv_label_create(scr);
  style_label(lbl_now, &f_med14, lv_color_white());
  lv_obj_set_pos(lbl_now, 74, 36);
  lv_obj_set_width(lbl_now, 700);
  lv_label_set_long_mode(lbl_now, LV_LABEL_LONG_DOT);

  static const char *map[] = {"24 ore", "7 giorni", "30 giorni", "12 mesi", ""};
  btnm = lv_btnmatrix_create(scr);
  lv_btnmatrix_set_map(btnm, map);
  lv_btnmatrix_set_btn_ctrl_all(btnm, LV_BTNMATRIX_CTRL_CHECKABLE);
  lv_btnmatrix_set_one_checked(btnm, true);
  lv_btnmatrix_set_btn_ctrl(btnm, 0, LV_BTNMATRIX_CTRL_CHECKED);
  lv_obj_set_size(btnm, 500, 46);
  lv_obj_set_pos(btnm, 12, 62);
  lv_obj_set_style_bg_opa(btnm, 0, 0);
  lv_obj_set_style_border_width(btnm, 0, 0);
  lv_obj_set_style_pad_all(btnm, 0, 0);
  lv_obj_set_style_pad_column(btnm, 8, 0);
  lv_obj_set_style_radius(btnm, 99, LV_PART_ITEMS);
  lv_obj_set_style_bg_color(btnm, lv_color_black(), LV_PART_ITEMS);
  lv_obj_set_style_bg_opa(btnm, 56, LV_PART_ITEMS);
  lv_obj_set_style_border_color(btnm, lv_color_white(), LV_PART_ITEMS);
  lv_obj_set_style_border_opa(btnm, 70, LV_PART_ITEMS);
  lv_obj_set_style_border_width(btnm, 1, LV_PART_ITEMS);
  lv_obj_set_style_shadow_width(btnm, 0, LV_PART_ITEMS);
  lv_obj_set_style_text_color(btnm, lv_color_white(), LV_PART_ITEMS);
  lv_obj_set_style_text_font(btnm, &f_semi18, LV_PART_ITEMS);
  lv_obj_set_style_bg_color(btnm, lv_color_white(), LV_PART_ITEMS | LV_STATE_CHECKED);
  lv_obj_set_style_bg_opa(btnm, 235, LV_PART_ITEMS | LV_STATE_CHECKED);
  lv_obj_set_style_text_color(btnm, hexc(0x152238), LV_PART_ITEMS | LV_STATE_CHECKED);
  lv_obj_add_event_cb(btnm, period_cb, LV_EVENT_VALUE_CHANGED, nullptr);

  lbl_stats = lv_label_create(scr);
  style_label(lbl_stats, &f_semi18, hexc(0xd8e0ee));
  lv_label_set_recolor(lbl_stats, true);
  lv_obj_align(lbl_stats, LV_ALIGN_TOP_RIGHT, -18, 74);

  card = make_glass(scr, true);
  lv_obj_set_size(card, 776, SCREEN_H - 120);
  lv_obj_set_pos(card, 12, 116);
  chart = lv_obj_create(card);
  lv_obj_remove_style_all(chart);
  lv_obj_set_size(chart, 776 - 8, SCREEN_H - 120 - 8);
  lv_obj_center(chart);
  lv_obj_clear_flag(chart, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_SCROLL_CHAIN | LV_OBJ_FLAG_GESTURE_BUBBLE);
  lv_obj_add_flag(chart, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(chart, chart_draw_cb, LV_EVENT_DRAW_MAIN, nullptr);
  lv_obj_add_event_cb(chart, chart_touch_cb, LV_EVENT_PRESSED, nullptr);
  lv_obj_add_event_cb(chart, chart_touch_cb, LV_EVENT_PRESSING, nullptr);
}

void ui_chart_open(const char *key) {
  if (!scr) create();
  strlcpy(curKey, key, sizeof(curKey));
  Grp g = group_of(key);
  if (g != grp) {
    period = P_24H;
    lv_btnmatrix_set_btn_ctrl(btnm, 0, LV_BTNMATRIX_CTRL_CHECKED);
  }
  grp = g;
  refresh();
  lv_scr_load_anim(scr, LV_SCR_LOAD_ANIM_MOVE_LEFT, 220, 0, false);
}

void ui_chart_update() {
  if (!ui_chart_active()) return;
  if (board_touch_active()) return;  // non cambiare il grafico sotto il dito
  int keep = sel;
  refresh();
  if (keep >= 0 && keep < M.n) sel = keep;
}

bool ui_chart_active() { return scr && lv_scr_act() == scr; }
