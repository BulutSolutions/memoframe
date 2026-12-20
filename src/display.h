#pragma once

#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include <lvgl.h>
#include <esp_heap_caps.h>

bool display_init();
lv_display_t* display_get_disp();
void display_set_brightness(uint8_t brightness);
void display_set_sleep(bool sleep);
bool display_is_sleeping();
void display_set_orientation(uint8_t orientation);
uint8_t display_get_orientation();
