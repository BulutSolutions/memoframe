#include "fonts.h"
#include "font_audiowide.h"
#include "font_dseg7.h"
#include "font_notosans_tr.h"
#include <Arduino.h>

constexpr size_t FONT_CACHE_SIZE = 24;
constexpr size_t TITLE_FONT_CACHE_SIZE = 8;
constexpr size_t CLOCK_FONT_CACHE_SIZE = 4;

static struct {
    uint16_t px;
    lv_font_t* font;
    uint32_t last_used;
} s_cache[FONT_CACHE_SIZE];

static struct {
    uint16_t px;
    lv_font_t* font;
    uint32_t last_used;
} s_title_cache[TITLE_FONT_CACHE_SIZE];

static struct {
    uint16_t px;
    lv_font_t* font;
    uint32_t last_used;
} s_clock_cache[CLOCK_FONT_CACHE_SIZE];

static uint32_t s_usage_counter = 0;

void fonts_init() {
    for (size_t i = 0; i < FONT_CACHE_SIZE; ++i) {
        if (s_cache[i].font != nullptr) {
            lv_tiny_ttf_destroy(s_cache[i].font);
        }
        s_cache[i].px = 0;
        s_cache[i].font = nullptr;
        s_cache[i].last_used = 0;
    }
    for (size_t i = 0; i < TITLE_FONT_CACHE_SIZE; ++i) {
        if (s_title_cache[i].font != nullptr) {
            lv_tiny_ttf_destroy(s_title_cache[i].font);
        }
        s_title_cache[i].px = 0;
        s_title_cache[i].font = nullptr;
        s_title_cache[i].last_used = 0;
    }
    for (size_t i = 0; i < CLOCK_FONT_CACHE_SIZE; ++i) {
        if (s_clock_cache[i].font != nullptr) {
            lv_tiny_ttf_destroy(s_clock_cache[i].font);
        }
        s_clock_cache[i].px = 0;
        s_clock_cache[i].font = nullptr;
        s_clock_cache[i].last_used = 0;
    }
    s_usage_counter = 0;
}

const lv_font_t* font_get(uint16_t px) {
    if (px == 0) return nullptr;

    s_usage_counter++;

    // 1. Check if already in cache
    for (size_t i = 0; i < FONT_CACHE_SIZE; ++i) {
        if (s_cache[i].px == px && s_cache[i].font != nullptr) {
            s_cache[i].last_used = s_usage_counter;
            return s_cache[i].font;
        }
    }

    // 2. Find empty slot
    for (size_t i = 0; i < FONT_CACHE_SIZE; ++i) {
        if (s_cache[i].font == nullptr) {
            lv_font_t* font = lv_tiny_ttf_create_data(kNotoSansTR, kNotoSansTRSize, px);
            if (font == nullptr) {
                return nullptr;
            }
            s_cache[i].px = px;
            s_cache[i].font = font;
            s_cache[i].last_used = s_usage_counter;
            return font;
        }
    }

    // 3. Evict LRU slot
    size_t lru_idx = 0;
    uint32_t min_used = s_cache[0].last_used;
    for (size_t i = 1; i < FONT_CACHE_SIZE; ++i) {
        if (s_cache[i].last_used < min_used) {
            min_used = s_cache[i].last_used;
            lru_idx = i;
        }
    }

    if (s_cache[lru_idx].font != nullptr) {
        lv_tiny_ttf_destroy(s_cache[lru_idx].font);
        s_cache[lru_idx].font = nullptr;
    }

    lv_font_t* font = lv_tiny_ttf_create_data(kNotoSansTR, kNotoSansTRSize, px);
    if (font == nullptr) {
        return nullptr;
    }

    s_cache[lru_idx].px = px;
    s_cache[lru_idx].font = font;
    s_cache[lru_idx].last_used = s_usage_counter;
    return font;
}

const lv_font_t* font_get_title(uint16_t px) {
    if (px == 0) return nullptr;

    s_usage_counter++;

    // 1. Check if already in cache
    for (size_t i = 0; i < TITLE_FONT_CACHE_SIZE; ++i) {
        if (s_title_cache[i].px == px && s_title_cache[i].font != nullptr) {
            s_title_cache[i].last_used = s_usage_counter;
            return s_title_cache[i].font;
        }
    }

    // 2. Find empty slot
    for (size_t i = 0; i < TITLE_FONT_CACHE_SIZE; ++i) {
        if (s_title_cache[i].font == nullptr) {
            lv_font_t* font = lv_tiny_ttf_create_data(kAudiowide, kAudiowideSize, px);
            if (font == nullptr) {
                return nullptr;
            }
            s_title_cache[i].px = px;
            s_title_cache[i].font = font;
            s_title_cache[i].last_used = s_usage_counter;
            return font;
        }
    }

    // 3. Evict LRU slot
    size_t lru_idx = 0;
    uint32_t min_used = s_title_cache[0].last_used;
    for (size_t i = 1; i < TITLE_FONT_CACHE_SIZE; ++i) {
        if (s_title_cache[i].last_used < min_used) {
            min_used = s_title_cache[i].last_used;
            lru_idx = i;
        }
    }

    if (s_title_cache[lru_idx].font != nullptr) {
        lv_tiny_ttf_destroy(s_title_cache[lru_idx].font);
        s_title_cache[lru_idx].font = nullptr;
    }

    lv_font_t* font = lv_tiny_ttf_create_data(kAudiowide, kAudiowideSize, px);
    if (font == nullptr) {
        return nullptr;
    }

    s_title_cache[lru_idx].px = px;
    s_title_cache[lru_idx].font = font;
    s_title_cache[lru_idx].last_used = s_usage_counter;
    return font;
}

const lv_font_t* font_get_clock(uint16_t px) {
    if (px == 0) return nullptr;

    s_usage_counter++;

    // 1. Check if already in cache
    for (size_t i = 0; i < CLOCK_FONT_CACHE_SIZE; ++i) {
        if (s_clock_cache[i].px == px && s_clock_cache[i].font != nullptr) {
            s_clock_cache[i].last_used = s_usage_counter;
            return s_clock_cache[i].font;
        }
    }

    // 2. Find empty slot
    for (size_t i = 0; i < CLOCK_FONT_CACHE_SIZE; ++i) {
        if (s_clock_cache[i].font == nullptr) {
            lv_font_t* font = lv_tiny_ttf_create_data(kDSEG7, kDSEG7Size, px);
            if (font == nullptr) {
                return nullptr;
            }
            s_clock_cache[i].px = px;
            s_clock_cache[i].font = font;
            s_clock_cache[i].last_used = s_usage_counter;
            return font;
        }
    }

    // 3. Evict LRU slot
    size_t lru_idx = 0;
    uint32_t min_used = s_clock_cache[0].last_used;
    for (size_t i = 1; i < CLOCK_FONT_CACHE_SIZE; ++i) {
        if (s_clock_cache[i].last_used < min_used) {
            min_used = s_clock_cache[i].last_used;
            lru_idx = i;
        }
    }

    if (s_clock_cache[lru_idx].font != nullptr) {
        lv_tiny_ttf_destroy(s_clock_cache[lru_idx].font);
        s_clock_cache[lru_idx].font = nullptr;
    }

    lv_font_t* font = lv_tiny_ttf_create_data(kDSEG7, kDSEG7Size, px);
    if (font == nullptr) {
        return nullptr;
    }

    s_clock_cache[lru_idx].px = px;
    s_clock_cache[lru_idx].font = font;
    s_clock_cache[lru_idx].last_used = s_usage_counter;
    return font;
}
