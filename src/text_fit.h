#pragma once

#include <lvgl.h>

#include <stdint.h>

uint16_t text_fit_best_size(const char* text,
                            const lv_font_t* (*get_font)(uint16_t px),
                            int32_t box_w,
                            int32_t box_h,
                            uint16_t min_px,
                            uint16_t max_px);

void text_fit_apply(lv_obj_t* label,
                    const char* text,
                    const lv_font_t* (*get_font)(uint16_t px),
                    int32_t box_w,
                    int32_t box_h,
                    uint16_t min_px,
                    uint16_t max_px);

// Fixed-size, single-line marquee. Returns one circular-scroll cycle in ms,
// or zero when the text fits without scrolling.
uint32_t text_marquee_apply(lv_obj_t* label,
                            const char* text,
                            const lv_font_t* (*get_font)(uint16_t px),
                            int32_t viewport_w,
                            uint16_t font_px);
