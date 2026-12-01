#pragma once
#include <lvgl.h>

// Icona meteo animata disegnata in tempo reale (circa 25 fotogrammi al secondo).
lv_obj_t *wicon_create(lv_obj_t *parent, lv_coord_t size);
void wicon_set_cond(lv_obj_t *icon, const char *cond, bool night);
