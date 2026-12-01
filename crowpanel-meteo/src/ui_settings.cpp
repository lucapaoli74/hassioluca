// Schermate ⚙ Impostazioni e scelta della rete Wi-Fi (elenco reti + tastiera a schermo).
#include <Arduino.h>
#include <WiFi.h>
#include <esp_chip_info.h>
#include "app.h"
#include "board.h"
#include "ui_common.h"

// ======================= Wi-Fi =======================
static lv_obj_t *wscr = nullptr, *wlist, *wstatus, *wpass_panel, *wta, *wkb, *wpass_title, *wmsg, *wspinner, *wbtn_eye;
static lv_timer_t *wtimer = nullptr;
static bool wcancellable = false;
static char wssid[33] = "";
static uint32_t wconnStart = 0;
static bool wconnecting = false;
static bool wscanning = false;

struct Net { char ssid[33]; int rssi; bool open; };
static Net nets[24];
static int nNets = 0;

void app_wifi_pause_reconnect(bool p);  // in main.cpp

static int rssi_pct(int rssi) {
  int p = 2 * (rssi + 100);
  return p < 0 ? 0 : p > 100 ? 100 : p;
}

static void wifi_close(bool connected) {
  if (wtimer) { lv_timer_del(wtimer); wtimer = nullptr; }
  WiFi.scanDelete();
  app_wifi_pause_reconnect(false);
  if (!connected && app_has_credentials() && !app_wifi_connected()) app_wifi_connect(nullptr, nullptr, false);
  ui_main_show();
  lv_obj_t *s = wscr;
  wscr = nullptr;
  if (s) lv_obj_del_delayed(s, 400);
}

static void start_scan() {
  if (wscanning) return;
  lv_label_set_text(wstatus, "Cerco le reti Wi-Fi…");
  WiFi.scanDelete();
  int r = WiFi.scanNetworks(true, false);
  wscanning = r == WIFI_SCAN_RUNNING || r >= 0;
  if (!wscanning) lv_label_set_text(wstatus, "Ricerca non riuscita, riprovo…");
}

static void net_click_cb(lv_event_t *e);

static void fill_list() {
  lv_obj_clean(wlist);
  for (int i = 0; i < nNets; i++) {
    lv_obj_t *row = lv_obj_create(wlist);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, lv_pct(100), 58);
    lv_obj_set_style_radius(row, 12, 0);
    lv_obj_set_style_bg_color(row, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(row, 14, 0);
    lv_obj_set_style_bg_opa(row, 60, LV_STATE_PRESSED);
    lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(row, net_click_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);

    int p = rssi_pct(nets[i].rssi);
    lv_obj_t *ic = lv_label_create(row);
    lv_label_set_text(ic, IC_WIFI);
    style_label(ic, &f_icon20, p > 60 ? hexc(0x4cff8a) : p > 30 ? hexc(0xffd24c) : hexc(0xff8a5b));
    lv_obj_align(ic, LV_ALIGN_LEFT_MID, 16, 0);
    lv_obj_t *nm = lv_label_create(row);
    lv_label_set_text(nm, nets[i].ssid);
    style_label(nm, &f_semi18, lv_color_white());
    lv_obj_set_width(nm, 520);
    lv_label_set_long_mode(nm, LV_LABEL_LONG_DOT);
    lv_obj_align(nm, LV_ALIGN_LEFT_MID, 56, 0);
    lv_obj_t *info = lv_label_create(row);
    char b[48];
    bool cur = app_wifi_connected() && !strcmp(WiFi.SSID().c_str(), nets[i].ssid);
    snprintf(b, sizeof(b), "%s%d%%  %s", cur ? "connessa · " : "", p, nets[i].open ? "aperta" : IC_LOCK);
    lv_label_set_text(info, b);
    style_label(info, &f_med14, hexc(0xc8d2e4));
    lv_obj_align(info, LV_ALIGN_RIGHT_MID, -16, 0);
  }
}

static void show_pass(bool show) {
  if (show) lv_obj_clear_flag(wpass_panel, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(wpass_panel, LV_OBJ_FLAG_HIDDEN);
}

static void set_msg(const char *t, uint32_t color) {
  lv_label_set_text(wmsg, t);
  lv_obj_set_style_text_color(wmsg, hexc(color), 0);
}

static void begin_connect() {
  const char *pass = lv_textarea_get_text(wta);
  wconnecting = true;
  wconnStart = millis();
  lv_obj_clear_flag(wspinner, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(wkb, LV_OBJ_FLAG_HIDDEN);
  char b[96];
  snprintf(b, sizeof(b), "Connessione a «%s»…", wssid);
  set_msg(b, 0xffffff);
  app_wifi_connect(wssid, pass, false);
}

static void net_click_cb(lv_event_t *e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  if (i < 0 || i >= nNets) return;
  strlcpy(wssid, nets[i].ssid, sizeof(wssid));
  char b[96];
  snprintf(b, sizeof(b), "Password per «%s»", wssid);
  lv_label_set_text(wpass_title, b);
  lv_textarea_set_text(wta, "");
  set_msg("", 0xffffff);
  lv_obj_add_flag(wspinner, LV_OBJ_FLAG_HIDDEN);
  lv_obj_clear_flag(wkb, LV_OBJ_FLAG_HIDDEN);
  show_pass(true);
  if (nets[i].open) begin_connect();
}

static void kb_cb(lv_event_t *e) {
  lv_event_code_t c = lv_event_get_code(e);
  if (c == LV_EVENT_READY) {
    if (strlen(lv_textarea_get_text(wta)) < 8) {
      set_msg("La password Wi-Fi ha almeno 8 caratteri.", 0xffb84c);
      return;
    }
    begin_connect();
  } else if (c == LV_EVENT_CANCEL) {
    show_pass(false);
  }
}

static void eye_cb(lv_event_t *) {
  bool hidden = lv_textarea_get_password_mode(wta);
  lv_textarea_set_password_mode(wta, !hidden);
  lv_label_set_text(lv_obj_get_child(wbtn_eye, 0), hidden ? IC_EYE_OFF : IC_EYE);
}

static void pass_back_cb(lv_event_t *) {
  if (wconnecting) {
    wconnecting = false;
    WiFi.disconnect(false);
  }
  show_pass(false);
}
static void wback_cb(lv_event_t *) { wifi_close(false); }
static void wrefresh_cb(lv_event_t *) { start_scan(); }

static void wtimer_cb(lv_timer_t *) {
  if (wscanning) {
    int n = WiFi.scanComplete();
    if (n == WIFI_SCAN_RUNNING) return;
    wscanning = false;
    if (n < 0) {
      lv_label_set_text(wstatus, "Ricerca non riuscita. Tocca " IC_REFRESH " per riprovare.");
    } else {
      nNets = 0;
      for (int i = 0; i < n; i++) {
        String s = WiFi.SSID(i);
        if (!s.length()) continue;
        int found = -1;
        for (int k = 0; k < nNets; k++) if (!strcmp(nets[k].ssid, s.c_str())) found = k;
        if (found >= 0) { if (WiFi.RSSI(i) > nets[found].rssi) nets[found].rssi = WiFi.RSSI(i); continue; }
        if (nNets >= 24) continue;
        strlcpy(nets[nNets].ssid, s.c_str(), 33);
        nets[nNets].rssi = WiFi.RSSI(i);
        nets[nNets].open = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;
        nNets++;
      }
      for (int a = 0; a < nNets; a++)
        for (int b = a + 1; b < nNets; b++)
          if (nets[b].rssi > nets[a].rssi) { Net t = nets[a]; nets[a] = nets[b]; nets[b] = t; }
      WiFi.scanDelete();
      char b[80];
      if (nNets) snprintf(b, sizeof(b), "%d reti trovate. Tocca la tua rete.", nNets);
      else snprintf(b, sizeof(b), "Nessuna rete trovata. Tocca " IC_REFRESH " per cercare di nuovo.");
      lv_label_set_text(wstatus, b);
      fill_list();
    }
  }
  if (wconnecting) {
    wl_status_t s = WiFi.status();
    if (s == WL_CONNECTED) {
      wconnecting = false;
      app_wifi_connect(wssid, lv_textarea_get_text(wta), true);  // salva (già connesso: nessuna riconnessione)
      set_msg(IC_OK "  Connesso! Scarico i dati…", 0x4cff8a);
      lv_obj_add_flag(wspinner, LV_OBJ_FLAG_HIDDEN);
      weather_request_now();
      lv_timer_t *t = lv_timer_create([](lv_timer_t *t) { lv_timer_del(t); wifi_close(true); }, 1200, nullptr);
      (void)t;
    } else if (millis() - wconnStart > 20000 || s == WL_CONNECT_FAILED || (s == WL_NO_SSID_AVAIL && millis() - wconnStart > 8000)) {
      wconnecting = false;
      WiFi.disconnect(false);
      lv_obj_add_flag(wspinner, LV_OBJ_FLAG_HIDDEN);
      lv_obj_clear_flag(wkb, LV_OBJ_FLAG_HIDDEN);
      set_msg(IC_WARN "  Connessione non riuscita: controlla la password e riprova.", 0xff8a7a);
    }
  }
}

void ui_wifi_open(bool cancellable) {
  if (wscr) return;
  wcancellable = cancellable;
  app_wifi_pause_reconnect(true);
  wscr = lv_obj_create(nullptr);
  lv_obj_clear_flag(wscr, LV_OBJ_FLAG_SCROLLABLE);
  bg_attach(wscr);
  int x = 18;
  if (cancellable) {
    lv_obj_t *b = make_round_btn(wscr, IC_BACK, wback_cb, nullptr);
    lv_obj_set_pos(b, 12, 8);
    x = 74;
  }
  lv_obj_t *t = lv_label_create(wscr);
  lv_label_set_text(t, IC_WIFI "  Rete Wi-Fi");
  style_label(t, &f_bold24, lv_color_white());
  lv_obj_set_pos(t, x, 8);
  wstatus = lv_label_create(wscr);
  style_label(wstatus, &f_med14, lv_color_white());
  lv_obj_set_pos(wstatus, x, 38);
  lv_obj_t *r = make_round_btn(wscr, IC_REFRESH, wrefresh_cb, nullptr);
  lv_obj_align(r, LV_ALIGN_TOP_RIGHT, -12, 8);

  lv_obj_t *card = make_glass(wscr, true);
  lv_obj_set_size(card, 776, SCREEN_H - 76);
  lv_obj_set_pos(card, 12, 66);
  wlist = lv_obj_create(card);
  lv_obj_remove_style_all(wlist);
  lv_obj_set_size(wlist, lv_pct(100), lv_pct(100));
  lv_obj_set_style_pad_all(wlist, 10, 0);
  lv_obj_set_style_pad_row(wlist, 6, 0);
  lv_obj_set_flex_flow(wlist, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_scroll_dir(wlist, LV_DIR_VER);

  // pannello password (sopra la lista)
  wpass_panel = lv_obj_create(wscr);
  lv_obj_remove_style_all(wpass_panel);
  lv_obj_set_size(wpass_panel, SCREEN_W, SCREEN_H);
  lv_obj_set_style_bg_color(wpass_panel, hexc(0x0b1022), 0);
  lv_obj_set_style_bg_opa(wpass_panel, LV_OPA_COVER, 0);
  lv_obj_clear_flag(wpass_panel, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(wpass_panel, LV_OBJ_FLAG_HIDDEN);
  lv_obj_t *pb = make_round_btn(wpass_panel, IC_BACK, pass_back_cb, nullptr);
  lv_obj_set_pos(pb, 12, 8);
  wpass_title = lv_label_create(wpass_panel);
  style_label(wpass_title, &f_bold24, lv_color_white());
  lv_obj_set_pos(wpass_title, 74, 16);
  wta = lv_textarea_create(wpass_panel);
  lv_textarea_set_one_line(wta, true);
  lv_textarea_set_password_mode(wta, true);
  lv_textarea_set_max_length(wta, 63);
  lv_textarea_set_placeholder_text(wta, "password");
  lv_obj_set_style_text_font(wta, &f_bold24, 0);
  lv_obj_set_size(wta, 640, 52);
  lv_obj_set_pos(wta, 74, 58);
  wbtn_eye = make_round_btn(wpass_panel, IC_EYE, eye_cb, nullptr);
  lv_obj_set_pos(wbtn_eye, 726, 60);
  wmsg = lv_label_create(wpass_panel);
  style_label(wmsg, &f_semi18, lv_color_white());
  lv_obj_set_pos(wmsg, 74, 120);
  wspinner = lv_spinner_create(wpass_panel, 1000, 60);
  lv_obj_set_size(wspinner, 80, 80);
  lv_obj_align(wspinner, LV_ALIGN_CENTER, 0, 80);
  lv_obj_add_flag(wspinner, LV_OBJ_FLAG_HIDDEN);
  wkb = lv_keyboard_create(wpass_panel);
  lv_keyboard_set_textarea(wkb, wta);
  lv_obj_set_size(wkb, SCREEN_W, 300);
  lv_obj_align(wkb, LV_ALIGN_BOTTOM_MID, 0, 0);
  lv_obj_set_style_text_font(wkb, &lv_font_montserrat_20, LV_PART_ITEMS);
  lv_obj_add_event_cb(wkb, kb_cb, LV_EVENT_ALL, nullptr);

  wtimer = lv_timer_create(wtimer_cb, 300, nullptr);
  nNets = 0;
  wscanning = false;
  wconnecting = false;
  lv_scr_load_anim(wscr, LV_SCR_LOAD_ANIM_FADE_ON, 200, 0, false);
  start_scan();
}

// ======================= Impostazioni =======================
static lv_obj_t *sscr = nullptr, *s_net, *s_info, *s_day_val, *s_night_val;

static void sback_cb(lv_event_t *) {
  app_save_settings();
  app_apply_brightness();
  ui_main_show();
  lv_obj_t *s = sscr;
  sscr = nullptr;
  if (s) lv_obj_del_delayed(s, 400);
}
static void change_net_cb(lv_event_t *) {
  lv_obj_t *s = sscr;
  sscr = nullptr;
  ui_wifi_open(true);
  if (s) lv_obj_del_delayed(s, 400);
}

static void slider_cb(lv_event_t *e) {
  lv_obj_t *sl = lv_event_get_target(e);
  bool night = (intptr_t)lv_event_get_user_data(e) == 1;
  int v = lv_slider_get_value(sl);
  char b[16];
  snprintf(b, sizeof(b), "%d%%", v);
  lv_label_set_text(night ? s_night_val : s_day_val, b);
  if (night) g_set.briNight = v;
  else g_set.briDay = v;
  app_preview_brightness(v);
  if (lv_event_get_code(e) == LV_EVENT_RELEASED) {
    app_save_settings();
  }
}

static lv_obj_t *card_title(lv_obj_t *card, const char *t) {
  lv_obj_t *l = lv_label_create(card);
  lv_label_set_text(l, t);
  style_label(l, &f_semi18, lv_color_white());
  lv_obj_set_pos(l, 16, 12);
  return l;
}

static lv_obj_t *mk_slider(lv_obj_t *card, int y, const char *label, int val, int mn, intptr_t which, lv_obj_t **valLbl) {
  lv_obj_t *l = lv_label_create(card);
  lv_label_set_text(l, label);
  style_label(l, &f_med14, hexc(0xc8d2e4));
  lv_obj_set_pos(l, 16, y);
  *valLbl = lv_label_create(card);
  char b[16];
  snprintf(b, sizeof(b), "%d%%", val);
  lv_label_set_text(*valLbl, b);
  style_label(*valLbl, &f_semi18, lv_color_white());
  lv_obj_align(*valLbl, LV_ALIGN_TOP_RIGHT, -16, y - 2);
  lv_obj_t *s = lv_slider_create(card);
  lv_slider_set_range(s, mn, 100);
  lv_slider_set_value(s, val, LV_ANIM_OFF);
  lv_obj_set_size(s, 320, 14);
  lv_obj_set_pos(s, 24, y + 32);
  lv_obj_set_ext_click_area(s, 16);
  lv_obj_set_style_bg_color(s, hexc(0xffc845), LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(s, lv_color_white(), LV_PART_KNOB);
  lv_obj_add_event_cb(s, slider_cb, LV_EVENT_VALUE_CHANGED, (void *)which);
  lv_obj_add_event_cb(s, slider_cb, LV_EVENT_RELEASED, (void *)which);
  return s;
}

static void fill_net() {
  char b[200];
  if (app_wifi_connected()) {
    snprintf(b, sizeof(b), "#4cff8a " IC_WIFI "#  %s\nSegnale %d%% · IP %s", WiFi.SSID().c_str(), rssi_pct(WiFi.RSSI()),
             WiFi.localIP().toString().c_str());
  } else if (app_has_credentials()) {
    snprintf(b, sizeof(b), "#ff6b6b " IC_WIFI "#  %s\nNon connesso, riprovo…", app_wifi_ssid());
  } else {
    snprintf(b, sizeof(b), "Nessuna rete configurata");
  }
  lv_label_set_text(s_net, b);
}

static void fill_info() {
  WeatherStatus ws = weather_status();
  char last[48] = "mai";
  if (ws.lastOkMs) snprintf(last, sizeof(last), "%lu s fa", (unsigned long)((millis() - ws.lastOkMs) / 1000));
  char upd[24] = "–";
  if (g_wd && g_wd->updated) {
    time_t t = g_wd->updated / 1000;
    struct tm tm;
    localtime_r(&t, &tm);
    snprintf(upd, sizeof(upd), "%d/%d %02d:%02d", tm.tm_mday, tm.tm_mon + 1, tm.tm_hour, tm.tm_min);
  }
  uint32_t up = millis() / 1000;
  char b[900];
  snprintf(b, sizeof(b),
           "#a8b6cc Modello#  Elecrow CrowPanel 7\" ESP32-S3\n"
           "#a8b6cc Revisione touch#  %s\n"
           "#a8b6cc Firmware#  %s (%s)\n"
           "#a8b6cc Chip#  %s rev %d · %d MHz\n"
           "#a8b6cc Flash / PSRAM#  %u MB / %u MB\n"
           "#a8b6cc Memoria libera#  %u KB interna · %u KB PSRAM\n"
           "#a8b6cc MAC#  %s\n"
           "#a8b6cc Ultimo download#  %s (%u KB)\n"
           "#a8b6cc Ultima misura#  %s\n"
           "#a8b6cc Download#  %u riusciti · %u errori\n"
           "#a8b6cc Ultimo errore#  %s\n"
           "#a8b6cc Acceso da#  %lu h %02lu min\n"
           "#a8b6cc Dati#  campingpoggiolo.it/meteo.json",
           board_revision(), FW_VERSION, __DATE__, ESP.getChipModel(), ESP.getChipRevision(), ESP.getCpuFreqMHz(),
           (unsigned)(ESP.getFlashChipSize() >> 20), (unsigned)(ESP.getPsramSize() >> 20),
           (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
           (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024), WiFi.macAddress().c_str(), last,
           (unsigned)(g_wd ? g_wd->bytes / 1024 : 0), upd, (unsigned)ws.okCount, (unsigned)ws.failCount,
           ws.lastError[0] ? ws.lastError : "nessuno", (unsigned long)(up / 3600), (unsigned long)(up / 60 % 60));
  lv_label_set_text(s_info, b);
}

void ui_settings_open() {
  if (sscr) return;
  sscr = lv_obj_create(nullptr);
  lv_obj_clear_flag(sscr, LV_OBJ_FLAG_SCROLLABLE);
  bg_attach(sscr);
  lv_obj_t *b = make_round_btn(sscr, IC_BACK, sback_cb, nullptr);
  lv_obj_set_pos(b, 12, 8);
  lv_obj_t *t = lv_label_create(sscr);
  lv_label_set_text(t, "Impostazioni");
  style_label(t, &f_bold24, lv_color_white());
  lv_obj_set_pos(t, 74, 18);

  // Wi-Fi
  lv_obj_t *c1 = make_glass(sscr, true);
  lv_obj_set_size(c1, 380, 152);
  lv_obj_set_pos(c1, 12, 66);
  card_title(c1, IC_WIFI "  Rete Wi-Fi");
  s_net = lv_label_create(c1);
  lv_label_set_recolor(s_net, true);
  style_label(s_net, &f_med14, lv_color_white());
  lv_obj_set_pos(s_net, 16, 44);
  lv_obj_set_width(s_net, 350);
  lv_label_set_long_mode(s_net, LV_LABEL_LONG_DOT);
  lv_obj_set_height(s_net, 40);
  lv_obj_t *cb = lv_btn_create(c1);
  lv_obj_set_size(cb, 180, 42);
  lv_obj_set_pos(cb, 16, 96);
  lv_obj_set_style_radius(cb, 99, 0);
  lv_obj_set_style_bg_color(cb, hexc(0x3fa8f5), 0);
  lv_obj_add_event_cb(cb, change_net_cb, LV_EVENT_CLICKED, nullptr);
  lv_obj_t *cbl = lv_label_create(cb);
  lv_label_set_text(cbl, "Cambia rete");
  lv_obj_set_style_text_font(cbl, &f_semi18, 0);
  lv_obj_center(cbl);

  // Luminosità
  lv_obj_t *c2 = make_glass(sscr, true);
  lv_obj_set_size(c2, 380, SCREEN_H - 66 - 152 - 10 - 10);
  lv_obj_set_pos(c2, 12, 66 + 152 + 10);
  card_title(c2, IC_SUN "  Luminosità");
  mk_slider(c2, 46, "Di giorno", g_set.briDay, 10, 0, &s_day_val);
  mk_slider(c2, 108, IC_MOON "  Di notte (22:00 – 7:00)", g_set.briNight, 1, 1, &s_night_val);
  lv_obj_t *n = lv_label_create(c2);
  lv_label_set_text(n, "Di notte un tocco riaccende lo schermo\nal massimo per un minuto.");
  style_label(n, &f_med14, hexc(0xa8b6cc));
  lv_obj_set_pos(n, 16, 168);

  // Info
  lv_obj_t *c3 = make_glass(sscr, true);
  lv_obj_set_size(c3, 384, SCREEN_H - 66 - 10);
  lv_obj_set_pos(c3, 404, 66);
  card_title(c3, IC_INFO "  Info");
  s_info = lv_label_create(c3);
  lv_label_set_recolor(s_info, true);
  style_label(s_info, &f_med14, lv_color_white());
  lv_obj_set_style_text_line_space(s_info, 6, 0);
  lv_obj_set_width(s_info, 356);
  lv_label_set_long_mode(s_info, LV_LABEL_LONG_WRAP);
  lv_obj_set_pos(s_info, 16, 44);

  fill_net();
  fill_info();
  lv_scr_load_anim(sscr, LV_SCR_LOAD_ANIM_MOVE_LEFT, 220, 0, false);
}

void ui_settings_tick() {
  if (sscr && lv_scr_act() == sscr) {
    fill_net();
    fill_info();
  }
}
