// Configurazione display/touch presa dagli esempi ufficiali Elecrow per il CrowPanel 7.0"
// (repo Elecrow-RD/CrowPanel-ESP32-Display-Course-File, gfx_conf.h V2.X e "7.0 v3.0 touch new code").
//  - Bus RGB565 a 16 bit, pclk 15 MHz, porch identici all'esempio ufficiale.
//  - Retroilluminazione PWM su GPIO 2.
//  - Touch GT911 su I2C SDA=19 SCL=20. Sulla revisione V3.0 il reset del GT911 passa
//    da un expander PCA9557 (0x18): lo rileviamo e ripetiamo la sequenza ufficiale.
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include <lgfx/v1/platforms/esp32s3/Panel_RGB.hpp>
#include <lgfx/v1/platforms/esp32s3/Bus_RGB.hpp>
#include <Wire.h>
#include <lvgl.h>
#include <esp_heap_caps.h>
#include "board.h"

class LGFX : public lgfx::LGFX_Device {
public:
  lgfx::Bus_RGB _bus;
  lgfx::Panel_RGB _panel;
  LGFX() {
    {
      auto cfg = _panel.config();
      cfg.memory_width = SCREEN_W;
      cfg.memory_height = SCREEN_H;
      cfg.panel_width = SCREEN_W;
      cfg.panel_height = SCREEN_H;
      cfg.offset_x = 0;
      cfg.offset_y = 0;
      _panel.config(cfg);
    }
    {
      auto cfg = _panel.config_detail();
      cfg.use_psram = 1;
      _panel.config_detail(cfg);
    }
    {
      auto cfg = _bus.config();
      cfg.panel = &_panel;
      cfg.pin_d0 = GPIO_NUM_15;  // B0
      cfg.pin_d1 = GPIO_NUM_7;   // B1
      cfg.pin_d2 = GPIO_NUM_6;   // B2
      cfg.pin_d3 = GPIO_NUM_5;   // B3
      cfg.pin_d4 = GPIO_NUM_4;   // B4
      cfg.pin_d5 = GPIO_NUM_9;   // G0
      cfg.pin_d6 = GPIO_NUM_46;  // G1
      cfg.pin_d7 = GPIO_NUM_3;   // G2
      cfg.pin_d8 = GPIO_NUM_8;   // G3
      cfg.pin_d9 = GPIO_NUM_16;  // G4
      cfg.pin_d10 = GPIO_NUM_1;  // G5
      cfg.pin_d11 = GPIO_NUM_14; // R0
      cfg.pin_d12 = GPIO_NUM_21; // R1
      cfg.pin_d13 = GPIO_NUM_47; // R2
      cfg.pin_d14 = GPIO_NUM_48; // R3
      cfg.pin_d15 = GPIO_NUM_45; // R4
      cfg.pin_henable = GPIO_NUM_41;
      cfg.pin_vsync = GPIO_NUM_40;
      cfg.pin_hsync = GPIO_NUM_39;
      cfg.pin_pclk = GPIO_NUM_0;
      cfg.freq_write = 15000000;
      cfg.hsync_polarity = 0;
      cfg.hsync_front_porch = 40;
      cfg.hsync_pulse_width = 48;
      cfg.hsync_back_porch = 40;
      cfg.vsync_polarity = 0;
      cfg.vsync_front_porch = 1;
      cfg.vsync_pulse_width = 31;
      cfg.vsync_back_porch = 13;
      cfg.pclk_active_neg = 1;
      cfg.de_idle_high = 0;
      cfg.pclk_idle_high = 0;
      _bus.config(cfg);
    }
    _panel.setBus(&_bus);
    setPanel(&_panel);
  }
};

static LGFX lcd;

#define PIN_BL 2
#define BL_CH 1
#define I2C_SDA 19
#define I2C_SCL 20
#define PCA9557_ADDR 0x18

static uint8_t gt_addr = 0;        // 0x5D o 0x14
static bool has_pca = false;
static volatile bool touch_now = false;
static volatile uint32_t last_touch = 0;
static bool swallow = false, swallowing = false;
static const char *rev_name = "V1/V2";

static bool i2c_probe(uint8_t a) {
  Wire.beginTransmission(a);
  return Wire.endTransmission() == 0;
}
static void pca_write(uint8_t reg, uint8_t v) {
  Wire.beginTransmission(PCA9557_ADDR);
  Wire.write(reg);
  Wire.write(v);
  Wire.endTransmission();
}

static bool gt_read(uint16_t reg, uint8_t *buf, size_t n) {
  Wire.beginTransmission(gt_addr);
  Wire.write(reg >> 8);
  Wire.write(reg & 0xFF);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)gt_addr, (int)n) != (int)n) return false;
  for (size_t i = 0; i < n; i++) buf[i] = Wire.read();
  return true;
}
static void gt_write8(uint16_t reg, uint8_t v) {
  Wire.beginTransmission(gt_addr);
  Wire.write(reg >> 8);
  Wire.write(reg & 0xFF);
  Wire.write(v);
  Wire.endTransmission();
}

static void touch_hw_init() {
  // Come nell'esempio ufficiale: GPIO38 basso.
  pinMode(38, OUTPUT);
  digitalWrite(38, LOW);
  Wire.begin(I2C_SDA, I2C_SCL, 400000);

  has_pca = i2c_probe(PCA9557_ADDR);
  if (has_pca) {
    // Sequenza Elecrow V3.0: IO0 = RESET GT911, IO1 = INT GT911.
    rev_name = "V3.0 (PCA9557)";
    pca_write(0x02, 0x00);  // nessuna inversione di polarità
    pca_write(0x03, 0x00);  // tutti in uscita
    pca_write(0x01, 0x00);  // IO0=0, IO1=0
    delay(20);
    pca_write(0x01, 0x01);  // IO0=1 (fine reset), INT basso -> indirizzo 0x5D
    delay(100);
    pca_write(0x03, 0x02);  // IO1 torna ingresso
    delay(50);
  }
  if (i2c_probe(0x5D)) gt_addr = 0x5D;
  else if (i2c_probe(0x14)) gt_addr = 0x14;
  Serial.printf("[touch] PCA9557:%s GT911:0x%02X\n", has_pca ? "si" : "no", gt_addr);
}

static bool touch_hw_read(int16_t &x, int16_t &y) {
  if (!gt_addr) return false;
  uint8_t st;
  if (!gt_read(0x814E, &st, 1)) return touch_now;  // errore I2C: mantieni lo stato
  if (!(st & 0x80)) return touch_now;               // dato non pronto: stato precedente
  uint8_t n = st & 0x0F;
  bool pressed = false;
  if (n > 0 && n <= 5) {
    uint8_t p[8];
    if (gt_read(0x8150, p, 8)) {
      x = p[0] | (p[1] << 8);
      y = p[2] | (p[3] << 8);
      pressed = true;
    }
  }
  gt_write8(0x814E, 0);
  return pressed;
}

// ---------------- LVGL ----------------
static lv_disp_draw_buf_t draw_buf;
static lv_disp_drv_t disp_drv;
static lv_indev_drv_t indev_drv;

static void flush_cb(lv_disp_drv_t *d, const lv_area_t *a, lv_color_t *c) {
  uint32_t w = a->x2 - a->x1 + 1, h = a->y2 - a->y1 + 1;
  lcd.pushImage(a->x1, a->y1, w, h, (lgfx::rgb565_t *)&c->full);
  lv_disp_flush_ready(d);
}

static void touch_cb(lv_indev_drv_t *, lv_indev_data_t *data) {
  static int16_t lx = 0, ly = 0;
  int16_t x = lx, y = ly;
  bool p = touch_hw_read(x, y);
  touch_now = p;
  if (p) {
    last_touch = millis();
    if (swallow && !swallowing) { swallowing = true; swallow = false; }
  }
  if (swallowing) {  // assorbe il tocco di "risveglio" finché il dito non si alza
    data->state = LV_INDEV_STATE_REL;
    if (!p) swallowing = false;
    return;
  }
  if (p) {
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x >= SCREEN_W) x = SCREEN_W - 1;
    if (y >= SCREEN_H) y = SCREEN_H - 1;
    lx = x;
    ly = y;
  }
  data->point.x = lx;
  data->point.y = ly;
  data->state = p ? LV_INDEV_STATE_PR : LV_INDEV_STATE_REL;
}

void board_init() {
  ledcSetup(BL_CH, 5000, 8);
  ledcAttachPin(PIN_BL, BL_CH);
  ledcWrite(BL_CH, 0);

  touch_hw_init();

  lcd.begin();
  lcd.fillScreen(TFT_BLACK);

  lv_init();
  // Due buffer di disegno in RAM interna (più veloce della PSRAM).
  const size_t lines = 40;
  size_t px = SCREEN_W * lines;
  lv_color_t *b1 = (lv_color_t *)heap_caps_malloc(px * sizeof(lv_color_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  lv_color_t *b2 = (lv_color_t *)heap_caps_malloc(px * sizeof(lv_color_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!b1 || !b2) {  // ripiego in PSRAM
    if (b1) heap_caps_free(b1);
    if (b2) heap_caps_free(b2);
    px = SCREEN_W * 80;
    b1 = (lv_color_t *)heap_caps_malloc(px * sizeof(lv_color_t), MALLOC_CAP_SPIRAM);
    b2 = nullptr;
  }
  lv_disp_draw_buf_init(&draw_buf, b1, b2, px);
  lv_disp_drv_init(&disp_drv);
  disp_drv.hor_res = SCREEN_W;
  disp_drv.ver_res = SCREEN_H;
  disp_drv.flush_cb = flush_cb;
  disp_drv.draw_buf = &draw_buf;
  lv_disp_drv_register(&disp_drv);

  lv_indev_drv_init(&indev_drv);
  indev_drv.type = LV_INDEV_TYPE_POINTER;
  indev_drv.read_cb = touch_cb;
  lv_indev_drv_register(&indev_drv);
}

void board_set_brightness(uint8_t pct) {
  if (pct > 100) pct = 100;
  // curva leggermente quadratica: i valori bassi restano regolabili
  uint32_t v = (uint32_t)pct * pct * 255 / 10000;
  if (pct > 0 && v < 3) v = 3;
  ledcWrite(BL_CH, v);
}

bool board_touch_active() { return touch_now; }
uint32_t board_last_touch_ms() { return last_touch; }
void board_swallow_next_touch(bool on) { swallow = on; }
const char *board_revision() { return rev_name; }
