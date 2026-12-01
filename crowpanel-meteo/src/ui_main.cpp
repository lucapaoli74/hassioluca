// Schermata principale: copia di meteo.html adattata a 800x480.
#include <Arduino.h>
#include <math.h>
#include "app.h"
#include "board.h"
#include "ui_common.h"
#include "ui_icon.h"

static lv_obj_t *scr;
static lv_obj_t *lbl_title, *lbl_sub, *pill, *pill_dot, *pill_ring, *lbl_live, *dots[2];
static lv_obj_t *tv, *tile0, *tile1;
static lv_obj_t *hero, *icon, *lbl_temp, *lbl_desc, *lbl_mm, *lbl_clock, *lbl_date, *lbl_hint, *lbl_wait;
static lv_obj_t *grid;
static lv_obj_t *tbl_card, *tbl, *tbl_title, *tbl_sub;

struct Tile {
  lv_obj_t *box, *bubble, *ico, *name, *val, *arrow;
  lv_span_t *sNum, *sUnit;
  char key[24];
  int16_t angle;  // decimi di grado mostrati
};
static Tile tiles[MAX_FIELDS];
static int nTiles = 0;
static char tileSig[MAX_FIELDS * 24] = "";

// ---------------- freccia del vento (canvas ruotato) ----------------
static lv_obj_t *arrow_canvas = nullptr;
static lv_color_t *arrow_buf = nullptr;
static const lv_img_dsc_t *arrow_img() {
  if (!arrow_canvas) {
    const int S = 26;
    arrow_buf = (lv_color_t *)lv_mem_alloc(LV_CANVAS_BUF_SIZE_TRUE_COLOR_ALPHA(S, S));
    arrow_canvas = lv_canvas_create(lv_layer_top());
    lv_obj_add_flag(arrow_canvas, LV_OBJ_FLAG_HIDDEN);
    lv_canvas_set_buffer(arrow_canvas, arrow_buf, S, S, LV_IMG_CF_TRUE_COLOR_ALPHA);
    lv_canvas_fill_bg(arrow_canvas, lv_color_black(), LV_OPA_TRANSP);
    lv_draw_rect_dsc_t rd;
    lv_draw_rect_dsc_init(&rd);
    rd.bg_color = hexc(0x16a085);
    lv_point_t head[3] = {{13, 1}, {22, 12}, {4, 12}};
    lv_canvas_draw_polygon(arrow_canvas, head, 3, &rd);
    lv_draw_line_dsc_t ld;
    lv_draw_line_dsc_init(&ld);
    ld.color = hexc(0x16a085);
    ld.width = 5;
    ld.round_end = 1;
    lv_point_t sh[2] = {{13, 10}, {13, 24}};
    lv_canvas_draw_line(arrow_canvas, sh, 2, &ld);
  }
  return lv_canvas_get_img(arrow_canvas);
}
static void anim_angle(void *img, int32_t v) { lv_img_set_angle((lv_obj_t *)img, (int16_t)(((v % 3600) + 3600) % 3600)); }

// ---------------- eventi ----------------
static void gear_cb(lv_event_t *) { ui_settings_open(); }
static void tile_cb(lv_event_t *e) {
  Tile *t = (Tile *)lv_event_get_user_data(e);
  ui_chart_open(t->key);
}
static void tv_cb(lv_event_t *) {
  lv_obj_t *act = lv_tileview_get_tile_act(tv);
  int idx = act == tile1 ? 1 : 0;
  for (int i = 0; i < 2; i++) lv_obj_set_style_bg_opa(dots[i], i == idx ? LV_OPA_COVER : 110, 0);
}
static void to_table_cb(lv_event_t *) { lv_obj_set_tile(tv, tile1, LV_ANIM_ON); }

// ---------------- costruzione ----------------
static lv_obj_t *mk_label(lv_obj_t *p, const lv_font_t *f, lv_color_t c, const char *txt) {
  lv_obj_t *l = lv_label_create(p);
  style_label(l, f, c);
  lv_label_set_text(l, txt);
  return l;
}

static void text_shadow(lv_obj_t *l) {
  // ombra leggera come text-shadow della pagina: non disponibile in LVGL 8 -> usiamo opacità piena
  (void)l;
}

static void build_tile(Tile &t, const char *key) {
  strlcpy(t.key, key, sizeof(t.key));
  t.box = lv_obj_create(grid);
  lv_obj_remove_style_all(t.box);
  lv_obj_set_size(t.box, 146, 74);
  lv_obj_set_style_radius(t.box, 16, 0);
  lv_obj_set_style_bg_opa(t.box, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(t.box, 1, 0);
  lv_obj_set_style_translate_y(t.box, -2, LV_STATE_PRESSED);
  lv_obj_clear_flag(t.box, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(t.box, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(t.box, tile_cb, LV_EVENT_CLICKED, &t);

  t.bubble = lv_obj_create(t.box);
  lv_obj_remove_style_all(t.bubble);
  lv_obj_set_size(t.bubble, 32, 32);
  lv_obj_set_pos(t.bubble, 8, 7);
  lv_obj_set_style_radius(t.bubble, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(t.bubble, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_grad_dir(t.bubble, LV_GRAD_DIR_HOR, 0);
  lv_obj_clear_flag(t.bubble, LV_OBJ_FLAG_CLICKABLE);
  lv_color_t a, b;
  key_grad(key, &a, &b);
  lv_obj_set_style_bg_color(t.bubble, a, 0);
  lv_obj_set_style_bg_grad_color(t.bubble, b, 0);
  t.ico = mk_label(t.bubble, &f_icon20, lv_color_white(), key_icon(key));
  lv_obj_set_style_text_font(t.ico, &f_semi18, 0);
  lv_obj_center(t.ico);

  t.name = mk_label(t.box, &f_med14, hexc(0x4f5f75), "");
  lv_obj_set_pos(t.name, 45, 5);
  lv_obj_set_width(t.name, 99);
  lv_label_set_long_mode(t.name, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_text_line_space(t.name, -2, 0);

  // valore grande + unità più piccola (come "12,4" "°C")
  t.val = lv_spangroup_create(t.box);
  lv_obj_set_pos(t.val, 10, 41);
  lv_obj_set_width(t.val, 132);
  lv_spangroup_set_mode(t.val, LV_SPAN_MODE_FIXED);
  lv_obj_set_height(t.val, 30);
  lv_obj_clear_flag(t.val, LV_OBJ_FLAG_CLICKABLE);
  t.sNum = lv_spangroup_new_span(t.val);
  t.sUnit = lv_spangroup_new_span(t.val);
  lv_style_set_text_font(&t.sNum->style, &f_bold24);
  lv_style_set_text_font(&t.sUnit->style, &f_semi18);

  t.arrow = nullptr;
  t.angle = -1;
  if (!strncmp(key, "wind", 4) || !strncmp(key, "winddir", 7) || !strcmp(key, "gust")) {
    t.arrow = lv_img_create(t.box);
    lv_img_set_src(t.arrow, arrow_img());
    lv_obj_set_pos(t.arrow, 112, 42);
    lv_img_set_pivot(t.arrow, 13, 13);
    lv_img_set_antialias(t.arrow, true);
    lv_obj_add_flag(t.arrow, LV_OBJ_FLAG_HIDDEN);
  }
}

static void tile_label(char *out, size_t n, const CurItem *c, const char *key) {
  const char *l = c && c->l[0] ? c->l : key;
  strlcpy(out, l, n);
  char *p = strstr(out, " (testo)");
  if (p) *p = 0;
}

// "12,4°C" -> "12,4" + "°C"; "SE" resta intero
static void set_value_spans(Tile &t, const char *txt) {
  const char *p = txt;
  while (*p && (strchr("0123456789,.-+", *p) || (unsigned char)*p == 0xE2)) {
    if ((unsigned char)*p == 0xE2) { if (strncmp(p, "\xE2\x88\x92", 3)) break; p += 3; continue; }  // segno meno
    p++;
  }
  if (p == txt) {
    lv_span_set_text(t.sNum, txt);
    lv_span_set_text(t.sUnit, "");
  } else {
    char num[24];
    size_t n = p - txt < (int)sizeof(num) - 1 ? p - txt : sizeof(num) - 1;
    memcpy(num, txt, n);
    num[n] = 0;
    while (*p == ' ') p++;
    char unit[24];
    snprintf(unit, sizeof(unit), "%s%s", (*p && strncmp(p, "°", 2) && *p != '%') ? " " : "", p);
    lv_span_set_text(t.sNum, num);
    lv_span_set_text(t.sUnit, unit);
  }
  lv_spangroup_refr_mode(t.val);
}

static void rebuild_tiles() {
  lv_obj_clean(grid);
  nTiles = 0;
  tileSig[0] = 0;
  if (!g_wd) return;
  for (int i = 0; i < g_wd->nFields && nTiles < MAX_FIELDS; i++) {
    const char *k = g_wd->fields[i];
    if (!wd_cur(g_wd, k)) continue;  // chiave senza dato: niente riquadro
    build_tile(tiles[nTiles++], k);
    strlcat(tileSig, k, sizeof(tileSig));
    strlcat(tileSig, ",", sizeof(tileSig));
  }
}

static void update_tiles() {
  char sig[sizeof(tileSig)] = "";
  for (int i = 0; i < g_wd->nFields; i++) {
    if (!wd_cur(g_wd, g_wd->fields[i])) continue;
    strlcat(sig, g_wd->fields[i], sizeof(sig));
    strlcat(sig, ",", sizeof(sig));
  }
  if (strcmp(sig, tileSig)) rebuild_tiles();
  bool dark = cond_dark_cards(g_wd->cond);
  const CurItem *wd = wd_cur(g_wd, "winddir");
  for (int i = 0; i < nTiles; i++) {
    Tile &t = tiles[i];
    const CurItem *c = wd_cur(g_wd, t.key);
    if (dark) {
      lv_obj_set_style_bg_color(t.box, hexc(0x10162a), 0);
      lv_obj_set_style_bg_opa(t.box, 184, 0);
      lv_obj_set_style_border_color(t.box, lv_color_white(), 0);
      lv_obj_set_style_border_opa(t.box, 30, 0);
      lv_obj_set_style_text_color(t.name, hexc(0xa8b6cc), 0);
      lv_color_t vc = lv_color_lighten(key_accent(t.key), 70);
      lv_style_set_text_color(&t.sNum->style, vc);
      lv_style_set_text_color(&t.sUnit->style, vc);
    } else {
      lv_obj_set_style_bg_color(t.box, lv_color_white(), 0);
      lv_obj_set_style_bg_opa(t.box, 219, 0);
      lv_obj_set_style_border_color(t.box, lv_color_white(), 0);
      lv_obj_set_style_border_opa(t.box, 140, 0);
      lv_obj_set_style_text_color(t.name, hexc(0x4f5f75), 0);
      lv_style_set_text_color(&t.sNum->style, key_accent(t.key));
      lv_style_set_text_color(&t.sUnit->style, key_accent(t.key));
    }
    char name[48];
    tile_label(name, sizeof(name), c, t.key);
    lv_label_set_text(t.name, name);
    set_value_spans(t, c && c->t[0] ? c->t : "–");
    if (t.arrow) {
      float dir = NAN;
      if (!strncmp(t.key, "winddir", 7) && c) dir = c->v;
      else if (wd) dir = wd->v;
      if (isnan(dir)) {
        lv_obj_add_flag(t.arrow, LV_OBJ_FLAG_HIDDEN);
      } else {
        lv_obj_clear_flag(t.arrow, LV_OBJ_FLAG_HIDDEN);
        int target = ((int)lroundf(dir) + 180) % 360 * 10;  // punta verso dove soffia il vento
        int from = t.angle < 0 ? target - 900 : t.angle;
        int diff = ((target - from) % 3600 + 5400) % 3600 - 1800;  // percorso più breve
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, t.arrow);
        lv_anim_set_exec_cb(&a, anim_angle);
        lv_anim_set_values(&a, from, from + diff);
        lv_anim_set_time(&a, 1200);
        lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
        lv_anim_start(&a);
        t.angle = target;
      }
    }
  }
}

// ---------------- tabella "Ultimi giorni" ----------------
static void tbl_draw_cb(lv_event_t *e) {
  lv_obj_draw_part_dsc_t *d = lv_event_get_draw_part_dsc(e);
  if (d->part != LV_PART_ITEMS) return;
  uint32_t row = d->id / 5, col = d->id % 5;
  if (row == 0) {
    d->label_dsc->color = hexc(0xa8b6cc);
    d->label_dsc->font = &f_med14;
    return;
  }
  d->label_dsc->font = col == 0 ? &f_semi18 : &f_bold24;
  if (row > 0 && d->rect_dsc) {
    d->rect_dsc->bg_opa = (row & 1) ? 0 : 20;
    d->rect_dsc->bg_color = lv_color_white();
  }
  if (col == 0) { d->label_dsc->color = lv_color_white(); return; }
  if (!g_wd) return;
  int idx = g_wd->nDays - (int)row;
  if (idx < 0) return;
  const DayRec &r = g_wd->days[idx];
  if (col == 1) d->label_dsc->color = lv_color_lighten(temp_color(r.tmin), 40);
  if (col == 2) d->label_dsc->color = lv_color_lighten(temp_color(r.tmax), 40);
  if (col == 3) d->label_dsc->color = hexc(0x9fb0ff);
  if (col == 4) d->label_dsc->color = hexc(0x5fe3b8);
}

static void day_name(char *out, size_t n, const DayRec &r) {
  struct tm tm = {};
  tm.tm_year = r.y - 1900;
  tm.tm_mon = r.m - 1;
  tm.tm_mday = r.d;
  tm.tm_hour = 12;
  mktime(&tm);
  if (time_valid()) {
    time_t now = time(nullptr);
    struct tm lt;
    localtime_r(&now, &lt);
    if (lt.tm_year == tm.tm_year && lt.tm_yday == tm.tm_yday) { snprintf(out, n, "Oggi"); return; }
    time_t y = now - 86400;
    localtime_r(&y, &lt);
    if (lt.tm_year == tm.tm_year && lt.tm_yday == tm.tm_yday) { snprintf(out, n, "Ieri"); return; }
  }
  snprintf(out, n, "%s %d %s", it_wday_short(tm.tm_wday), r.d, it_month_short(r.m - 1));
}

static void update_table() {
  int rows = g_wd ? (g_wd->nDays < 7 ? g_wd->nDays : 7) : 0;
  lv_table_set_row_cnt(tbl, rows + 1);
  for (int i = 0; i < rows; i++) {
    const DayRec &r = g_wd->days[g_wd->nDays - 1 - i];
    char b[40], v[24];
    day_name(b, sizeof(b), r);
    lv_table_set_cell_value(tbl, i + 1, 0, b);
    fmt_num(v, sizeof(v), r.tmin, 1); snprintf(b, sizeof(b), "%s°", v); lv_table_set_cell_value(tbl, i + 1, 1, b);
    fmt_num(v, sizeof(v), r.tmax, 1); snprintf(b, sizeof(b), "%s°", v); lv_table_set_cell_value(tbl, i + 1, 2, b);
    fmt_num(v, sizeof(v), r.rain, 1); snprintf(b, sizeof(b), "%s mm", v); lv_table_set_cell_value(tbl, i + 1, 3, b);
    fmt_num(v, sizeof(v), r.gust, 1); snprintf(b, sizeof(b), "%s km/h", v); lv_table_set_cell_value(tbl, i + 1, 4, b);
  }
  if (!rows) lv_label_set_text(tbl_sub, "Nessun riepilogo giornaliero disponibile.");
  else lv_label_set_text(tbl_sub, "Minima, massima, pioggia e raffica massima di ogni giorno");
}

// ---------------- hero ----------------
static void hero_style(const char *cond) {
  bool bright = !strcmp(cond, "sun") || !strcmp(cond, "partly") || !strcmp(cond, "cloudy") || !strcmp(cond, "snow") ||
                !strcmp(cond, "fog") || !strcmp(cond, "wind");
  lv_obj_set_style_bg_color(hero, bright ? hexc(0x0b1430) : lv_color_white(), 0);
  lv_obj_set_style_bg_opa(hero, bright ? 70 : 36, 0);
}

static void update_hero() {
  hero_style(g_wd->cond);
  const CurItem *t = wd_cur(g_wd, "temp");
  const CurItem *f = wd_cur(g_wd, "feels");
  lv_label_set_text(lbl_temp, t && t->t[0] ? t->t : "–");
  // colore della temperatura (come --tc), schiarito per leggibilità
  lv_obj_set_style_text_color(lbl_temp, t ? lv_color_lighten(temp_color(t->v), 90) : lv_color_white(), 0);
  char b[96];
  const char *ct = cond_text(g_wd->cond);
  if (f && f->t[0]) snprintf(b, sizeof(b), "%s%spercepita %s", ct, ct[0] ? " · " : "", f->t);
  else snprintf(b, sizeof(b), "%s", ct);
  lv_label_set_text(lbl_desc, b);

  float mn = NAN, mx = NAN;
  const char *mnAt = "", *mxAt = "";
  if (g_wd->hasMinmax) { mn = g_wd->mmMin; mx = g_wd->mmMax; mnAt = g_wd->minAt; mxAt = g_wd->maxAt; }
  if (isnan(mn)) { const CurItem *c = wd_cur(g_wd, "temp_min"); if (c) mn = c->v; }
  if (isnan(mx)) { const CurItem *c = wd_cur(g_wd, "temp_max"); if (c) mx = c->v; }
  char a1[16], a2[16];
  fmt_num(a1, sizeof(a1), mn, 1);
  fmt_num(a2, sizeof(a2), mx, 1);
  snprintf(b, sizeof(b), "#7fc4ff " IC_CARET_DOWN "# min %s°%s%s     #ffb27a " IC_CARET_UP "# max %s°%s%s", a1,
           mnAt[0] ? " alle " : "", mnAt, a2, mxAt[0] ? " alle " : "", mxAt);
  lv_label_set_text(lbl_mm, b);
  wicon_set_cond(icon, g_wd->cond, g_wd->night);
  lv_obj_add_flag(lbl_wait, LV_OBJ_FLAG_HIDDEN);
}

void ui_main_create() {
  scr = lv_obj_create(nullptr);
  lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
  bg_attach(scr);

  // ---- barra superiore ----
  lbl_title = mk_label(scr, &f_semi18, lv_color_white(), "Meteo Camping Il Poggiolo");
  lv_obj_set_pos(lbl_title, 18, 8);
  lv_obj_set_width(lbl_title, 520);
  lv_label_set_long_mode(lbl_title, LV_LABEL_LONG_DOT);
  lbl_sub = mk_label(scr, &f_med14, lv_color_white(), "");
  lv_obj_set_style_text_opa(lbl_sub, 230, 0);
  lv_obj_set_pos(lbl_sub, 18, 31);

  pill = lv_obj_create(scr);
  lv_obj_remove_style_all(pill);
  lv_obj_set_height(pill, 30);
  lv_obj_set_width(pill, LV_SIZE_CONTENT);
  lv_obj_set_style_radius(pill, 99, 0);
  lv_obj_set_style_bg_color(pill, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(pill, 56, 0);
  lv_obj_set_style_pad_left(pill, 28, 0);
  lv_obj_set_style_pad_right(pill, 12, 0);
  lv_obj_clear_flag(pill, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
  lv_obj_align(pill, LV_ALIGN_TOP_RIGHT, -112, 12);
  pill_ring = lv_obj_create(pill);
  lv_obj_remove_style_all(pill_ring);
  lv_obj_set_style_radius(pill_ring, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(pill_ring, 0, 0);
  lv_obj_set_style_border_width(pill_ring, 2, 0);
  lv_obj_set_style_border_color(pill_ring, hexc(0x4cff8a), 0);
  lv_obj_set_size(pill_ring, 10, 10);
  lv_obj_add_flag(pill_ring, LV_OBJ_FLAG_IGNORE_LAYOUT);
  pill_dot = lv_obj_create(pill);
  lv_obj_remove_style_all(pill_dot);
  lv_obj_set_size(pill_dot, 10, 10);
  lv_obj_set_style_radius(pill_dot, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(pill_dot, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(pill_dot, hexc(0x4cff8a), 0);
  lv_obj_set_pos(pill_dot, -18, 10);
  lv_obj_add_flag(pill_dot, LV_OBJ_FLAG_IGNORE_LAYOUT);
  lv_obj_set_pos(pill_ring, -18, 10);
  lbl_live = mk_label(pill, &f_med14, lv_color_white(), "in attesa…");
  lv_obj_align(lbl_live, LV_ALIGN_LEFT_MID, 0, 0);

  for (int i = 0; i < 2; i++) {
    dots[i] = lv_obj_create(scr);
    lv_obj_remove_style_all(dots[i]);
    lv_obj_set_size(dots[i], 8, 8);
    lv_obj_set_style_radius(dots[i], LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(dots[i], lv_color_white(), 0);
    lv_obj_set_style_bg_opa(dots[i], i == 0 ? LV_OPA_COVER : 110, 0);
    lv_obj_align(dots[i], LV_ALIGN_TOP_RIGHT, -84 + i * 14, 23);
  }
  make_round_btn(scr, IC_GEAR, gear_cb, nullptr);
  lv_obj_align(lv_obj_get_child(scr, -1), LV_ALIGN_TOP_RIGHT, -12, 4);

  // ---- tileview: pagina principale + "Ultimi giorni" ----
  tv = lv_tileview_create(scr);
  lv_obj_set_size(tv, SCREEN_W, SCREEN_H - 58);
  lv_obj_set_pos(tv, 0, 58);
  lv_obj_set_style_bg_opa(tv, 0, 0);
  lv_obj_set_scrollbar_mode(tv, LV_SCROLLBAR_MODE_OFF);
  tile0 = lv_tileview_add_tile(tv, 0, 0, LV_DIR_RIGHT);
  tile1 = lv_tileview_add_tile(tv, 1, 0, LV_DIR_LEFT);
  lv_obj_add_event_cb(tv, tv_cb, LV_EVENT_VALUE_CHANGED, nullptr);

  hero = make_glass(tile0, false);
  lv_obj_set_style_radius(hero, 22, 0);
  lv_obj_set_size(hero, 768, 170);
  lv_obj_set_pos(hero, 16, 0);
  icon = wicon_create(hero, 150);
  lv_obj_set_pos(icon, 8, 9);
  lbl_temp = mk_label(hero, &f_temp100, lv_color_white(), "–");
  lv_obj_set_pos(lbl_temp, 168, 4);
  lbl_desc = mk_label(hero, &f_semi18, lv_color_white(), "");
  lv_obj_set_pos(lbl_desc, 174, 104);
  lbl_mm = mk_label(hero, &f_med14, lv_color_white(), "");
  lv_label_set_recolor(lbl_mm, true);
  lv_obj_set_pos(lbl_mm, 174, 134);
  lbl_wait = mk_label(hero, &f_semi18, lv_color_white(), "Scarico i dati della stazione…");
  lv_obj_set_pos(lbl_wait, 174, 104);

  lbl_clock = mk_label(hero, &f_bold32, lv_color_white(), "--:--");
  lv_obj_align(lbl_clock, LV_ALIGN_TOP_RIGHT, -16, 12);
  lbl_date = mk_label(hero, &f_med14, lv_color_white(), "");
  lv_obj_align(lbl_date, LV_ALIGN_TOP_RIGHT, -16, 54);
  lbl_hint = mk_label(hero, &f_med14, lv_color_white(), "Ultimi giorni " IC_RIGHT);
  lv_obj_set_style_text_opa(lbl_hint, 200, 0);
  lv_obj_align(lbl_hint, LV_ALIGN_BOTTOM_RIGHT, -16, -12);
  lv_obj_add_flag(lbl_hint, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_ext_click_area(lbl_hint, 14);
  lv_obj_add_event_cb(lbl_hint, to_table_cb, LV_EVENT_CLICKED, nullptr);

  grid = lv_obj_create(tile0);
  lv_obj_remove_style_all(grid);
  lv_obj_set_size(grid, 776, SCREEN_H - 58 - 178);
  lv_obj_set_pos(grid, 12, 178);
  lv_obj_set_style_pad_all(grid, 4, 0);
  lv_obj_set_style_pad_row(grid, 8, 0);
  lv_obj_set_style_pad_column(grid, 8, 0);
  lv_obj_set_flex_flow(grid, LV_FLEX_FLOW_ROW_WRAP);
  lv_obj_set_scroll_dir(grid, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(grid, LV_SCROLLBAR_MODE_ACTIVE);

  // ---- pagina 2: tabella ----
  tbl_card = make_glass(tile1, true);
  lv_obj_set_size(tbl_card, 768, SCREEN_H - 58 - 12);
  lv_obj_set_pos(tbl_card, 16, 0);
  tbl_title = mk_label(tbl_card, &f_bold24, lv_color_white(), "Ultimi giorni");
  lv_obj_set_pos(tbl_title, 20, 14);
  tbl_sub = mk_label(tbl_card, &f_med14, hexc(0xa8b6cc), "");
  lv_obj_set_pos(tbl_sub, 20, 46);
  lv_obj_t *back = mk_label(tbl_card, &f_med14, hexc(0xa8b6cc), IC_LEFT " scorri a destra per tornare");
  lv_obj_align(back, LV_ALIGN_TOP_RIGHT, -20, 20);

  tbl = lv_table_create(tbl_card);
  lv_obj_set_pos(tbl, 8, 72);
  lv_obj_set_size(tbl, 750, 330);
  lv_obj_set_style_bg_opa(tbl, 0, 0);
  lv_obj_set_style_border_width(tbl, 0, 0);
  lv_obj_set_style_bg_opa(tbl, 0, LV_PART_ITEMS);
  lv_obj_set_style_border_width(tbl, 1, LV_PART_ITEMS);
  lv_obj_set_style_border_side(tbl, LV_BORDER_SIDE_BOTTOM, LV_PART_ITEMS);
  lv_obj_set_style_border_color(tbl, lv_color_white(), LV_PART_ITEMS);
  lv_obj_set_style_border_opa(tbl, 30, LV_PART_ITEMS);
  lv_obj_set_style_pad_ver(tbl, 8, LV_PART_ITEMS);
  lv_obj_set_style_pad_hor(tbl, 12, LV_PART_ITEMS);
  lv_obj_set_style_text_color(tbl, lv_color_white(), LV_PART_ITEMS);
  lv_obj_clear_flag(tbl, LV_OBJ_FLAG_SCROLLABLE);
  lv_table_set_col_cnt(tbl, 5);
  static const lv_coord_t W[5] = {210, 120, 120, 140, 160};
  static const char *H[5] = {"GIORNO", "MIN " IC_CARET_DOWN, "MAX " IC_CARET_UP, "PIOGGIA", "RAFFICA MAX"};
  for (int i = 0; i < 5; i++) {
    lv_table_set_col_width(tbl, i, W[i]);
    lv_table_set_cell_value(tbl, 0, i, H[i]);
  }
  lv_obj_add_event_cb(tbl, tbl_draw_cb, LV_EVENT_DRAW_PART_BEGIN, nullptr);
  update_table();
}

void ui_main_show() { lv_scr_load_anim(scr, LV_SCR_LOAD_ANIM_FADE_ON, 250, 0, false); }

void ui_main_update() {
  if (!g_wd) return;
  bg_set_cond(g_wd->cond);
  lv_label_set_text(lbl_title, g_wd->title[0] ? g_wd->title : "Meteo Camping Il Poggiolo");
  char b[160];
  if (g_wd->altitude != INT32_MIN) snprintf(b, sizeof(b), "Quota %d m s.l.m.", g_wd->altitude);
  else snprintf(b, sizeof(b), "%s", g_wd->location);
  lv_label_set_text(lbl_sub, b);
  update_hero();
  update_tiles();
  update_table();
}

// ---------------- ogni secondo ----------------
static void ring_anim(void *o, int32_t v) {
  lv_obj_t *r = (lv_obj_t *)o;
  int s = 10 + v / 10;  // 10 -> 20 px
  lv_obj_set_size(r, s, s);
  lv_obj_set_pos(r, -18 - (s - 10) / 2, 10 - (s - 10) / 2);
  lv_obj_set_style_border_opa(r, (lv_opa_t)(200 - v * 2), 0);
}
static int pill_state = -1;

void ui_main_tick() {
  char b[64];
  if (time_valid()) {
    time_t now = time(nullptr);
    struct tm tm;
    localtime_r(&now, &tm);
    snprintf(b, sizeof(b), "%02d:%02d", tm.tm_hour, tm.tm_min);
    lv_label_set_text(lbl_clock, b);
    snprintf(b, sizeof(b), "%s %d %s", it_wday_long(tm.tm_wday), tm.tm_mday, it_month_long(tm.tm_mon));
    lv_label_set_text(lbl_date, b);
  }

  // pallino live: 0 verde, 1 arancio, 2 rosso, 3 grigio (in attesa)
  WeatherStatus ws = weather_status();
  int state;
  if (!app_wifi_connected() || ws.consecutiveFails >= 3) {
    state = 2;
    snprintf(b, sizeof(b), "nessuna rete");
  } else if (!g_wd) {
    state = 3;
    snprintf(b, sizeof(b), "in attesa dati…");
  } else {
    char hm[8] = "--:--";
    if (g_wd->updated) fmt_hm(hm, sizeof(hm), g_wd->updated);
    bool old = g_wd->updated == 0 || (time_valid() && now_ms() - g_wd->updated > 30LL * 60 * 1000);
    state = old ? 1 : 0;
    if (old && g_wd->updated && time_valid() && now_ms() - g_wd->updated > 20LL * 3600 * 1000) {
      time_t t = g_wd->updated / 1000;
      struct tm tm;
      localtime_r(&t, &tm);
      snprintf(b, sizeof(b), "live %d/%d %s", tm.tm_mday, tm.tm_mon + 1, hm);
    } else {
      snprintf(b, sizeof(b), "live %s", hm);
    }
  }
  lv_label_set_text(lbl_live, b);
  if (state != pill_state) {
    static const uint32_t col[4] = {0x4cff8a, 0xffb84c, 0xff4d4d, 0xc0c8d8};
    lv_obj_set_style_bg_color(pill_dot, hexc(col[state]), 0);
    lv_anim_del(pill_ring, nullptr);
    if (state == 0) {
      lv_obj_clear_flag(pill_ring, LV_OBJ_FLAG_HIDDEN);
      lv_anim_t a;
      lv_anim_init(&a);
      lv_anim_set_var(&a, pill_ring);
      lv_anim_set_exec_cb(&a, ring_anim);
      lv_anim_set_values(&a, 0, 100);
      lv_anim_set_time(&a, 1400);
      lv_anim_set_repeat_delay(&a, 600);
      lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
      lv_anim_start(&a);
    } else {
      lv_obj_add_flag(pill_ring, LV_OBJ_FLAG_HIDDEN);
    }
    pill_state = state;
  }
}
