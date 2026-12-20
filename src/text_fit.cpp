#include "text_fit.h"
#include <string.h>

namespace {

constexpr int32_t kHorizontalSafetyPx = 8;
constexpr int32_t kVerticalSafetyPx = 16;

int32_t line_space_for_font(const lv_font_t* font) {
    if (!font) return 2;
    const int32_t line_height = font->line_height;
    return line_height <= 20 ? 2 : (line_height <= 32 ? 4 : 6);
}

static size_t utf8_char_count(const char* s) {
    if (!s) return 0;
    size_t count = 0;
    const uint8_t* ptr = reinterpret_cast<const uint8_t*>(s);
    while (*ptr) {
        if ((reinterpret_cast<uintptr_t>(ptr) & 3U) == 0) {
            while (true) {
                uint32_t w = *reinterpret_cast<const uint32_t*>(ptr);
                // Check if any byte is 0 (null) or >= 0x80 (non-ASCII)
                if (((w - 0x01010101u) & ~w & 0x80808080u) != 0 || (w & 0x80808080u) != 0) {
                    break;
                }
                count += 4;
                ptr += 4;
            }
        }
        if (!*ptr) break;
        if ((*ptr & 0xC0) != 0x80) count++;
        ptr++;
    }
    return count;
}

bool text_fits(const char* text,
               const lv_font_t* font,
               int32_t box_w,
               int32_t box_h) {
    if (text == nullptr || text[0] == '\0') {
        return true;
    }
    if (font == nullptr || box_w <= 0 || box_h <= 0) {
        return false;
    }

    const int32_t safe_w = box_w - kHorizontalSafetyPx;
    const int32_t safe_h = box_h - kVerticalSafetyPx;
    if (safe_w <= 0 || safe_h <= 0) return false;

    lv_point_t size{};
    lv_text_get_size(&size,
                     text,
                     font,
                     0,
                     line_space_for_font(font),
                     safe_w,
                     LV_TEXT_FLAG_NONE);
    return size.x <= safe_w && size.y <= safe_h;
}

}  // namespace

uint16_t text_fit_best_size(const char* text,
                            const lv_font_t* (*get_font)(uint16_t px),
                            int32_t box_w,
                            int32_t box_h,
                            uint16_t min_px,
                            uint16_t max_px) {
    if (get_font == nullptr || min_px > max_px) {
        return min_px;
    }
    if (text == nullptr || text[0] == '\0') {
        return max_px;
    }

    size_t char_count = utf8_char_count(text);

    // Dynamic length-based ceiling to optimize font sizing for long sentences
    uint16_t ceiling = max_px;
    if (char_count >= 160) {
        ceiling = 16;
    } else if (char_count >= 110) {
        ceiling = 18;
    } else if (char_count >= 75) {
        ceiling = 22;
    } else if (char_count >= 45) {
        ceiling = 28;
    } else if (char_count >= 25) {
        ceiling = 40;
    } else if (char_count >= 14) {
        ceiling = 56;
    } else if (char_count >= 8) {
        ceiling = 80;
    }

    if (ceiling > max_px) ceiling = max_px;
    if (ceiling < min_px) ceiling = min_px;

    uint32_t low = min_px;
    uint32_t high = ceiling;
    uint16_t best = min_px;
    bool found = false;

    // Binary search for optimal pixel size
    while (low <= high) {
        const uint16_t mid = static_cast<uint16_t>(low + (high - low) / 2U);
        const lv_font_t* font = get_font(mid);
        if (text_fits(text, font, box_w, box_h)) {
            best = mid;
            found = true;
            low = static_cast<uint32_t>(mid) + 1U;
        } else {
            if (mid == 0U) {
                break;
            }
            high = static_cast<uint32_t>(mid) - 1U;
        }
    }

    return found ? best : min_px;
}

void text_fit_apply(lv_obj_t* label,
                    const char* text,
                    const lv_font_t* (*get_font)(uint16_t px),
                    int32_t box_w,
                    int32_t box_h,
                    uint16_t min_px,
                    uint16_t max_px) {
    if (label == nullptr) {
        return;
    }

    const char* safe_text = (text != nullptr) ? text : "";
    lv_label_set_text(label, safe_text);
    // Keep the rendered wrap width identical to the measured width. The
    // horizontal reserve protects glyph overhang; the vertical reserve covers
    // line spacing, descenders and the +/-3 px burn-in jitter.
    const int32_t safe_w = box_w > kHorizontalSafetyPx
        ? box_w - kHorizontalSafetyPx : box_w;
    lv_obj_set_width(label, safe_w);
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);

    if (get_font == nullptr) {
        return;
    }

    const uint16_t px = text_fit_best_size(safe_text,
                                           get_font,
                                           box_w,
                                           box_h,
                                           min_px,
                                           max_px);
    const lv_font_t* font = get_font(px);
    if (font != nullptr) {
        lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
        lv_obj_set_style_text_line_space(label, line_space_for_font(font), 0);
    }
}

uint32_t text_marquee_apply(lv_obj_t* label,
                            const char* text,
                            const lv_font_t* (*get_font)(uint16_t px),
                            int32_t viewport_w,
                            uint16_t font_px) {
    if (!label || !get_font || viewport_w <= 0 || font_px == 0) return 0;

    const lv_font_t* font = get_font(font_px);
    if (!font) return 0;

    // MemoFrame card fields are capped at 256 bytes. Flatten explicit line
    // breaks so every value follows the same one-line marquee contract.
    char single_line[256] = {};
    const char* source = text ? text : "";
    // Reserve explicit leading/trailing whitespace. LVGL's circular marquee
    // can place the first/last glyph exactly on the label edge; the two
    // character insets keep glyph overhangs clear of the rounded AMOLED
    // corners and make each loop enter/leave cleanly.
    constexpr size_t kEdgeGapChars = 2;
    size_t write = kEdgeGapChars;
    single_line[0] = ' ';
    single_line[1] = ' ';
    bool previous_space = true;
    while (*source != '\0' &&
           write + 1 + kEdgeGapChars < sizeof(single_line)) {
        char ch = *source++;
        if (ch == '\n' || ch == '\r' || ch == '\t') ch = ' ';
        if (ch == ' ' && previous_space) continue;
        single_line[write++] = ch;
        previous_space = ch == ' ';
    }
    if (write > kEdgeGapChars &&
        write + kEdgeGapChars < sizeof(single_line)) {
        single_line[write++] = ' ';
        single_line[write++] = ' ';
    }
    single_line[write] = '\0';

    lv_obj_set_width(label, viewport_w);
    lv_obj_set_height(label, static_cast<int32_t>(font->line_height) + 12);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
    lv_obj_set_style_text_line_space(label, 0, LV_PART_MAIN);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_label_set_long_mode(label, LV_LABEL_LONG_SCROLL_CIRCULAR);

    lv_point_t measured{};
    lv_text_get_size(&measured, single_line, font, 0, 0, 32767,
                     LV_TEXT_FLAG_NONE);
    uint32_t duration_ms = 0;
    if (measured.x > viewport_w) {
        constexpr uint32_t kPixelsPerSecond = 90;
        const uint32_t wait_gap =
            static_cast<uint32_t>(lv_font_get_glyph_width(font, ' ', ' ')) * 3U;
        const uint32_t travel = static_cast<uint32_t>(measured.x) + wait_gap;
        duration_ms = (travel * 1000U) / kPixelsPerSecond;
        if (duration_ms < 4000U) duration_ms = 4000U;
        if (duration_ms > 30000U) duration_ms = 30000U;
    }
    lv_obj_set_style_anim_duration(label, duration_ms, LV_PART_MAIN);
    lv_label_set_text(label, single_line);
    return duration_ms;
}
