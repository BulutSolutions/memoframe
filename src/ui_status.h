#pragma once

#include <Arduino.h>
#include <lvgl.h>

void ui_status_init(lv_obj_t* parent);
void ui_status_tick();
void ui_status_show();
void ui_status_hide();
bool ui_status_is_visible();
// True when (x, y) lands on the visible Settings gear (its LVGL click opens Settings; no card tap then).
bool ui_status_gear_hit(int16_t x, int16_t y);
void ui_status_handle_tap(int16_t x, int16_t y);

void ui_status_open_clock();
void ui_status_close_clock();
void ui_status_toggle_clock();
bool ui_status_clock_is_open();
