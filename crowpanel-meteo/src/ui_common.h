#pragma once
#include <lvgl.h>
#include <time.h>
#include "weather.h"

#define FW_VERSION "1.0.0"

// Icone Font Awesome 6 (incluse nei font generati, vedi tools/gen_fonts.sh)
#define IC_CARET_UP "\xEF\x83\x98"      // F0D8
#define IC_CARET_DOWN "\xEF\x83\x97"    // F0D7
#define IC_WIFI "\xEF\x87\xAB"          // F1EB
#define IC_GEAR "\xEF\x80\x93"          // F013
#define IC_BACK "\xEF\x81\xA0"          // F060
#define IC_RIGHT "\xEF\x81\x94"         // F054
#define IC_LEFT "\xEF\x81\x93"          // F053
#define IC_OK "\xEF\x80\x8C"            // F00C
#define IC_CLOSE "\xEF\x80\x8D"         // F00D
#define IC_LOCK "\xEF\x80\xA3"          // F023
#define IC_REFRESH "\xEF\x80\xA1"       // F021
#define IC_INFO "\xEF\x81\x9A"          // F05A
#define IC_SUN "\xEF\x86\x85"           // F185
#define IC_MOON "\xEF\x86\x86"          // F186
#define IC_SIGNAL "\xEF\x80\x92"        // F012
#define IC_WARN "\xEF\x81\xB1"          // F071
#define IC_EYE "\xEF\x81\xAE"           // F06E
#define IC_EYE_OFF "\xEF\x81\xB0"       // F070
#define IC_THERMO "\xEF\x8B\x89"        // F2C9
#define IC_THERMO_LOW "\xEF\x9D\xAB"    // F76B
#define IC_THERMO_HIGH "\xEF\x9D\xA9"   // F769
#define IC_DROP "\xEF\x81\x83"          // F043
#define IC_WIND "\xEF\x9C\xAE"          // F72E
#define IC_COMPASS "\xEF\x85\x8E"       // F14E
#define IC_GAUGE "\xEF\x98\xA5"         // F625
#define IC_RAIN "\xEF\x9C\xBD"          // F73D
#define IC_SHOWERS "\xEF\x9D\x80"       // F740
#define IC_UMBRELLA "\xEF\x83\xA9"      // F0E9
#define IC_SOLAR "\xEF\x96\xBA"         // F5BA
#define IC_GLASSES "\xEF\x94\xB0"       // F530
#define IC_CALENDAR "\xEF\x81\xB3"      // F073
#define IC_CLOCK "\xEF\x80\x97"         // F017

LV_FONT_DECLARE(f_med14);
LV_FONT_DECLARE(f_semi18);
LV_FONT_DECLARE(f_bold24);
LV_FONT_DECLARE(f_bold32);
LV_FONT_DECLARE(f_icon20);
LV_FONT_DECLARE(f_temp100);

// Colori
lv_color_t hexc(uint32_t rgb);
lv_color_t temp_color(float t);           // scala della pagina web (blu freddo -> arancio/rosso caldo)
lv_color_t key_accent(const char *key);   // colore del valore nei riquadri
void key_grad(const char *key, lv_color_t *a, lv_color_t *b);  // gradiente del bollino
const char *key_icon(const char *key);
const char *cond_text(const char *cond);
bool cond_dark_cards(const char *cond);

// Formattazione italiana
void fmt_num(char *out, size_t n, float v, int decimals);  // 12.4 -> "12,4"
void fmt_hm(char *out, size_t n, int64_t ms);              // "14:35" (ora locale)
const char *it_wday_short(int wday);                        // "lun"
const char *it_wday_long(int wday);
const char *it_month_short(int mon);                        // 0..11 -> "gen"
const char *it_month_long(int mon);
bool time_valid();                                          // NTP sincronizzato
int64_t now_ms();

// Sfondo a gradiente (800x480, condiviso tra le schermate)
const lv_img_dsc_t *bg_image();
void bg_set_cond(const char *cond);   // ricalcola se cambia
lv_obj_t *bg_attach(lv_obj_t *scr);   // aggiunge l'immagine di sfondo a una schermata

// Stili comuni
lv_obj_t *make_glass(lv_obj_t *parent, bool dark);
lv_obj_t *make_round_btn(lv_obj_t *parent, const char *icon, lv_event_cb_t cb, void *ud);
void style_label(lv_obj_t *l, const lv_font_t *f, lv_color_t c);
