#pragma once

#include <lvgl.h>
#include <stdint.h>

// The 480x480 AMOLED has physically rounded corners. Decorative backgrounds may
// fill the panel, but readable content stays inside these bounds.
constexpr int16_t UI_CORNER_TEXT_INSET = 36;
constexpr int16_t UI_SAFE_CONTENT_INSET = 48;
constexpr int16_t UI_SAFE_CONTENT_WIDTH = 384;

// === CANONICAL AMOLED DESIGN TOKENS ===
namespace amoled {
    constexpr uint32_t COLOR_CANVAS          = 0x000000;  // 0mW true black
    constexpr uint32_t COLOR_SURFACE_SUBTLE  = 0x0C0E14;  // Anti-smear moving surface
    constexpr uint32_t COLOR_SURFACE_CARD    = 0x141720;  // Platter container bg
    constexpr uint32_t COLOR_SURFACE_BORDER  = 0x242A38;  // 1px Platter boundary stroke
    
    constexpr uint32_t COLOR_TEXT_PRIMARY    = 0xF2F5F8;  // 95% Anti-halation primary off-white
    constexpr uint32_t COLOR_TEXT_SECONDARY  = 0xD0D7DE;  // 80% Cool Silver (high legibility on micro-displays)
    constexpr uint32_t COLOR_TEXT_MUTED      = 0x9DA7B5;  // 65% Crisp Slate (readable captions/timestamps)
    
    constexpr uint32_t COLOR_ACCENT_PRIMARY  = 0x00E599;  // Emerald (High lm/W)
    constexpr uint32_t COLOR_ACCENT_INFO     = 0x00C8FF;  // Cyan
    constexpr uint32_t COLOR_ACCENT_WARN     = 0xFFB300;  // Amber
    constexpr uint32_t COLOR_ACCENT_DANGER   = 0xFF3B56;  // Coral Red
    
    constexpr int32_t CARD_RADIUS            = 16;
    constexpr int32_t BUTTON_RADIUS          = 14;
    constexpr int32_t MIN_HITBOX             = 56;
    constexpr int32_t EXT_CLICK_AREA         = 16;
}

// === THEME FUNCTIONS ===
lv_color_t ui_theme_black();
lv_color_t ui_theme_surface_subtle();
lv_color_t ui_theme_surface_card();
lv_color_t ui_theme_surface_border();

lv_color_t ui_theme_white();  // Returns anti-halation primary off-white (0xF2F5F8)
lv_color_t ui_theme_text_primary();
lv_color_t ui_theme_text_secondary();
lv_color_t ui_theme_text_muted();

lv_color_t ui_theme_accent();
lv_color_t ui_theme_text_on_accent();
lv_color_t ui_theme_error();

// === COMPONENT STYLING HELPERS ===
void ui_theme_style_card(lv_obj_t* card);
void ui_theme_style_outline_button(lv_obj_t* button, lv_color_t color);
void ui_theme_style_filled_button(lv_obj_t* button, lv_color_t color);
