#pragma once

#include <Arduino.h>
#include <lvgl.h>

void ui_touch_init(lv_display_t* disp);
bool ui_touch_is_pressed();
uint32_t ui_touch_get_last_touch_ms();
// LVGL owner only: physical-button input is activity too.
void ui_touch_note_activity();
void ui_touch_set_enabled(bool enabled);
// Swipe/tap/long-press handling that drives the app UI (cards, HUD, menu). Defaults to
// enabled. LVGL still receives input while app gestures are disabled.
void ui_touch_set_gestures_enabled(bool enabled);
