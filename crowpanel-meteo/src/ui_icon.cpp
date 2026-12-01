#include "ui_icon.h"
#include <Arduino.h>
#include <math.h>
#include <string.h>

enum Kind { K_SUN, K_PARTLY, K_CLOUDY, K_RAIN, K_STORM, K_SNOW, K_FOG, K_WIND, K_NIGHT };

struct IconState {
  Kind kind;
  bool night;
  lv_timer_t *timer;
};

static Kind kind_of(const char *c) {
  if (!strcmp(c, "sun")) return K_SUN;
  if (!strcmp(c, "partly")) return K_PARTLY;
  if (!strcmp(c, "cloudy")) return K_CLOUDY;
  if (!strcmp(c, "rain")) return K_RAIN;
  if (!strcmp(c, "storm")) return K_STORM;
  if (!strcmp(c, "snow")) return K_SNOW;
  if (!strcmp(c, "fog")) return K_FOG;
  if (!strcmp(c, "wind")) return K_WIND;
  if (!strcmp(c, "night")) return K_NIGHT;
  return K_CLOUDY;
}

// ---- primitive ----
static void circle(lv_draw_ctx_t *ctx, float cx, float cy, float r, lv_color_t c, lv_opa_t opa) {
  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.radius = LV_RADIUS_CIRCLE;
  d.bg_color = c;
  d.bg_opa = opa;
  lv_area_t a = {(lv_coord_t)lroundf(cx - r), (lv_coord_t)lroundf(cy - r), (lv_coord_t)lroundf(cx + r),
                 (lv_coord_t)lroundf(cy + r)};
  lv_draw_rect(ctx, &d, &a);
}
static void rrect(lv_draw_ctx_t *ctx, float x1, float y1, float x2, float y2, float rad, lv_color_t c, lv_opa_t opa) {
  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.radius = (lv_coord_t)rad;
  d.bg_color = c;
  d.bg_opa = opa;
  lv_area_t a = {(lv_coord_t)x1, (lv_coord_t)y1, (lv_coord_t)x2, (lv_coord_t)y2};
  lv_draw_rect(ctx, &d, &a);
}
static void line(lv_draw_ctx_t *ctx, float x1, float y1, float x2, float y2, float w, lv_color_t c, lv_opa_t opa) {
  lv_draw_line_dsc_t d;
  lv_draw_line_dsc_init(&d);
  d.color = c;
  d.width = (lv_coord_t)w;
  d.opa = opa;
  d.round_start = 1;
  d.round_end = 1;
  lv_point_t p1 = {(lv_coord_t)lroundf(x1), (lv_coord_t)lroundf(y1)};
  lv_point_t p2 = {(lv_coord_t)lroundf(x2), (lv_coord_t)lroundf(y2)};
  lv_draw_line(ctx, &d, &p1, &p2);
}
static void poly(lv_draw_ctx_t *ctx, const float *xy, int n, float ox, float oy, float s, lv_color_t c) {
  lv_point_t p[8];
  for (int i = 0; i < n; i++) p[i] = {(lv_coord_t)lroundf(ox + xy[2 * i] * s), (lv_coord_t)lroundf(oy + xy[2 * i + 1] * s)};
  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.bg_color = c;
  d.bg_opa = LV_OPA_COVER;
  lv_draw_polygon(ctx, &d, p, n);
}

// Nuvola: cerchi + base arrotondata, con ombra morbida. (cx,cy) = centro, w = larghezza
static void cloud(lv_draw_ctx_t *ctx, float cx, float cy, float w, lv_color_t col, lv_opa_t shadow) {
  float h = w * 0.36f;
  if (shadow) {
    rrect(ctx, cx - w / 2 + 4, cy + 6, cx + w / 2 + 4, cy + h + 8, h / 2, lv_color_black(), shadow);
  }
  circle(ctx, cx - w * 0.20f, cy + h * 0.10f, w * 0.22f, col, LV_OPA_COVER);
  circle(ctx, cx + w * 0.08f, cy - h * 0.25f, w * 0.29f, col, LV_OPA_COVER);
  circle(ctx, cx + w * 0.30f, cy + h * 0.18f, w * 0.18f, col, LV_OPA_COVER);
  rrect(ctx, cx - w / 2, cy + h * 0.05f, cx + w / 2, cy + h, h * 0.48f, col, LV_OPA_COVER);
}

static void sun(lv_draw_ctx_t *ctx, float cx, float cy, float r, uint32_t ms) {
  float ang = ms * (2 * (float)M_PI / 14000.0f);  // un giro ogni 14 s, come la pagina
  lv_color_t ray = lv_color_hex(0xffd34d);
  for (int i = 0; i < 12; i++) {
    float a = ang + i * (float)M_PI / 6;
    float r1 = r * 1.30f, r2 = r * ((i & 1) ? 1.62f : 1.80f);
    line(ctx, cx + cosf(a) * r1, cy + sinf(a) * r1, cx + cosf(a) * r2, cy + sinf(a) * r2, r * 0.16f, ray, LV_OPA_COVER);
  }
  float pulse = 0.5f + 0.5f * sinf(ms / 900.0f);
  circle(ctx, cx, cy, r * (1.18f + 0.06f * pulse), lv_color_hex(0xffe27a), 90);
  circle(ctx, cx, cy, r, lv_color_hex(0xffc531), LV_OPA_COVER);
  circle(ctx, cx - r * 0.25f, cy - r * 0.25f, r * 0.55f, lv_color_hex(0xffe066), 160);
}

static void moon(lv_draw_ctx_t *ctx, float cx, float cy, float r, uint32_t ms) {
  float glow = 0.5f + 0.5f * sinf(ms / 1500.0f);
  circle(ctx, cx, cy, r * (1.55f + 0.10f * glow), lv_color_hex(0xfff3c4), 14);
  circle(ctx, cx, cy, r * (1.25f + 0.06f * glow), lv_color_hex(0xfff3c4), 20);
  // falce: cerchio pieno con una maschera circolare invertita
  lv_area_t cut = {(lv_coord_t)(cx - r * 0.35f), (lv_coord_t)(cy - r * 1.25f), (lv_coord_t)(cx + r * 1.55f),
                   (lv_coord_t)(cy + r * 0.65f)};
  lv_draw_mask_radius_param_t mp;
  lv_draw_mask_radius_init(&mp, &cut, LV_RADIUS_CIRCLE, true);
  int16_t id = lv_draw_mask_add(&mp, nullptr);
  circle(ctx, cx, cy, r, lv_color_hex(0xfff1b8), LV_OPA_COVER);
  lv_draw_mask_free_param(&mp);
  lv_draw_mask_remove_id(id);
}

static void stars(lv_draw_ctx_t *ctx, float x0, float y0, float s, uint32_t ms) {
  static const float P[][3] = {{0.70f, 0.18f, 1.0f}, {0.86f, 0.42f, 0.7f}, {0.58f, 0.62f, 0.6f},
                               {0.18f, 0.12f, 0.6f}, {0.84f, 0.78f, 0.8f}, {0.40f, 0.86f, 0.5f}};
  for (int i = 0; i < 6; i++) {
    float tw = 0.5f + 0.5f * sinf(ms / 600.0f + i * 1.7f);
    float x = x0 + P[i][0] * s, y = y0 + P[i][1] * s, r = s * 0.022f * P[i][2] * (0.7f + 0.6f * tw);
    lv_opa_t o = (lv_opa_t)(90 + 165 * tw);
    line(ctx, x - r * 2.4f, y, x + r * 2.4f, y, 2, lv_color_white(), o);
    line(ctx, x, y - r * 2.4f, x, y + r * 2.4f, 2, lv_color_white(), o);
    circle(ctx, x, y, r, lv_color_white(), o);
  }
}

static void draw_cb(lv_event_t *e) {
  lv_obj_t *obj = lv_event_get_target(e);
  IconState *st = (IconState *)lv_obj_get_user_data(obj);
  if (!st) return;
  lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
  lv_area_t a;
  lv_obj_get_coords(obj, &a);
  float x0 = a.x1, y0 = a.y1, S = lv_area_get_width(&a);
  float cx = x0 + S / 2, cy = y0 + S / 2;
  uint32_t ms = millis();
  float drift = sinf(ms / 2200.0f) * S * 0.05f;  // nuvole che scorrono
  lv_color_t white = lv_color_hex(0xffffff);

  switch (st->kind) {
    case K_SUN:
      sun(ctx, cx, cy, S * 0.22f, ms);
      break;
    case K_NIGHT:
      stars(ctx, x0, y0, S, ms);
      moon(ctx, cx - S * 0.06f, cy + S * 0.02f, S * 0.24f, ms);
      break;
    case K_PARTLY:
      if (st->night) {
        stars(ctx, x0, y0, S, ms);
        moon(ctx, cx - S * 0.10f, cy - S * 0.14f, S * 0.18f, ms);
      } else {
        sun(ctx, cx - S * 0.12f, cy - S * 0.13f, S * 0.16f, ms);
      }
      cloud(ctx, cx + S * 0.08f + drift, cy + S * 0.08f, S * 0.62f, white, 50);
      break;
    case K_CLOUDY:
      cloud(ctx, cx - S * 0.12f - drift, cy - S * 0.12f, S * 0.50f, lv_color_hex(0xd5dde8), 40);
      cloud(ctx, cx + S * 0.06f + drift, cy + S * 0.06f, S * 0.66f, white, 55);
      break;
    case K_RAIN:
    case K_STORM: {
      bool storm = st->kind == K_STORM;
      lv_color_t cc = storm ? lv_color_hex(0x8d94b0) : lv_color_hex(0xe3e9f3);
      if (storm) cloud(ctx, cx - S * 0.14f - drift, cy - S * 0.22f, S * 0.46f, lv_color_hex(0x5b6280), 40);
      // gocce che cadono
      float top = cy + S * 0.18f, h = S * 0.32f;
      for (int i = 0; i < 7; i++) {
        float ph = fmodf(ms / 700.0f + i * 0.37f, 1.0f);
        float x = cx - S * 0.26f + i * S * 0.085f - ph * S * 0.05f;
        float y = top + ph * h;
        lv_opa_t o = (lv_opa_t)(255 * (1 - ph * 0.7f));
        line(ctx, x, y, x - S * 0.025f, y + S * 0.08f, S * 0.028f, lv_color_hex(0x8fd3ff), o);
      }
      cloud(ctx, cx + drift * 0.6f, cy - S * 0.08f, S * 0.68f, cc, 60);
      if (storm) {
        uint32_t ph = ms % 2600;
        if (ph < 120 || (ph > 230 && ph < 340)) {
          static const float BOLT1[] = {0.02f, 0.00f, 0.13f, 0.00f, 0.06f, 0.16f, -0.05f, 0.16f};
          static const float BOLT2[] = {0.10f, 0.13f, -0.04f, 0.36f, 0.00f, 0.13f};
          float bx = cx - S * 0.03f, by = cy + S * 0.10f;
          poly(ctx, BOLT1, 4, bx, by, S, lv_color_hex(0xffd400));
          poly(ctx, BOLT2, 3, bx, by, S, lv_color_hex(0xffd400));
          circle(ctx, bx + S * 0.03f, by + S * 0.18f, S * 0.22f, lv_color_hex(0xfff3a0), 45);
        }
      }
      break;
    }
    case K_SNOW: {
      float top = cy + S * 0.16f, h = S * 0.34f;
      for (int i = 0; i < 8; i++) {
        float ph = fmodf(ms / 2600.0f + i * 0.29f, 1.0f);
        float x = cx - S * 0.28f + i * S * 0.08f + sinf(ms / 500.0f + i) * S * 0.025f;
        float y = top + ph * h;
        lv_opa_t o = (lv_opa_t)(255 * (1 - ph * 0.6f));
        float r = S * (0.020f + 0.008f * (i % 3));
        line(ctx, x - r * 1.6f, y, x + r * 1.6f, y, 2, white, o);
        line(ctx, x - r * 0.8f, y - r * 1.4f, x + r * 0.8f, y + r * 1.4f, 2, white, o);
        line(ctx, x - r * 0.8f, y + r * 1.4f, x + r * 0.8f, y - r * 1.4f, 2, white, o);
      }
      cloud(ctx, cx + drift * 0.6f, cy - S * 0.10f, S * 0.68f, white, 50);
      break;
    }
    case K_FOG: {
      cloud(ctx, cx + drift * 0.4f, cy - S * 0.16f, S * 0.58f, lv_color_hex(0xe6ebf0), 40);
      for (int i = 0; i < 4; i++) {
        float off = sinf(ms / 1600.0f + i * 1.3f) * S * 0.07f;
        float y = cy + S * 0.10f + i * S * 0.085f;
        float w = S * (0.62f - (i & 1) * 0.12f);
        line(ctx, cx - w / 2 + off, y, cx + w / 2 + off, y, S * 0.04f, lv_color_hex(0xf2f5f8), 210);
      }
      break;
    }
    case K_WIND: {
      for (int i = 0; i < 3; i++) {
        float y = cy - S * 0.20f + i * S * 0.20f;
        float len = S * (0.58f - i * 0.10f);
        float ph = fmodf(ms / 1400.0f + i * 0.33f, 1.0f);
        float sx = x0 + S * 0.08f + ph * S * 0.20f;
        lv_opa_t o = (lv_opa_t)(255 * sinf(ph * (float)M_PI) * 0.6f + 100);
        line(ctx, sx, y, sx + len, y, S * 0.045f, white, o);
        // ricciolo finale
        lv_draw_arc_dsc_t ad;
        lv_draw_arc_dsc_init(&ad);
        ad.color = white;
        ad.width = (lv_coord_t)(S * 0.045f);
        ad.opa = o;
        ad.rounded = 1;
        lv_point_t c = {(lv_coord_t)(sx + len), (lv_coord_t)(y - S * 0.06f)};
        lv_draw_arc(ctx, &ad, &c, (uint16_t)(S * 0.06f), 270, 180);
      }
      break;
    }
  }
}

static void tick_cb(lv_timer_t *t) { lv_obj_invalidate((lv_obj_t *)t->user_data); }

static void del_cb(lv_event_t *e) {
  IconState *st = (IconState *)lv_obj_get_user_data(lv_event_get_target(e));
  if (st) {
    lv_timer_del(st->timer);
    lv_mem_free(st);
  }
}

lv_obj_t *wicon_create(lv_obj_t *parent, lv_coord_t size) {
  lv_obj_t *o = lv_obj_create(parent);
  lv_obj_remove_style_all(o);
  lv_obj_set_size(o, size, size);
  lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
  IconState *st = (IconState *)lv_mem_alloc(sizeof(IconState));
  st->kind = K_CLOUDY;
  st->night = false;
  st->timer = lv_timer_create(tick_cb, 40, o);
  lv_obj_set_user_data(o, st);
  lv_obj_add_event_cb(o, draw_cb, LV_EVENT_DRAW_MAIN, nullptr);
  lv_obj_add_event_cb(o, del_cb, LV_EVENT_DELETE, nullptr);
  // i raggi del sole escono un po' dal riquadro: allarga l'area ridisegnata
  lv_obj_set_style_pad_all(o, 0, 0);
  return o;
}

void wicon_set_cond(lv_obj_t *icon, const char *cond, bool night) {
  IconState *st = (IconState *)lv_obj_get_user_data(icon);
  if (!st) return;
  st->kind = kind_of(cond);
  st->night = night;
  lv_obj_invalidate(icon);
}
