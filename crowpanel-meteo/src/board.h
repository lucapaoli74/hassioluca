// Driver Elecrow CrowPanel 7" ESP32-S3 (DIS08070H): display RGB 800x480, touch GT911, retroilluminazione.
#pragma once
#include <Arduino.h>

#define SCREEN_W 800
#define SCREEN_H 480

// Inizializza display, touch e LVGL (driver display + input).
void board_init();

// Luminosità 0-100 %.
void board_set_brightness(uint8_t percent);

// true se nell'ultima lettura il dito era sul vetro.
bool board_touch_active();

// millis() dell'ultimo tocco.
uint32_t board_last_touch_ms();

// Se impostato, il prossimo tocco viene "assorbito" (serve a riaccendere lo schermo
// di notte senza premere per sbaglio un pulsante).
void board_swallow_next_touch(bool on);

// Revisione hardware rilevata (per la schermata Info).
const char *board_revision();
