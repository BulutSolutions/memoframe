#pragma once
#include <lvgl.h>
#include <stdint.h>

void fonts_init();

// Primary Readable Font (Noto Sans) - Flashcards, Subtitles, Details, Body
const lv_font_t* font_get(uint16_t px);

// Display & Header Font (Audiowide) - Menu Titles, Section Headers
const lv_font_t* font_get_title(uint16_t px);

// Digital 7-Segment Font (DSEG7 Classic) - Hero Digital Clock
const lv_font_t* font_get_clock(uint16_t px);
