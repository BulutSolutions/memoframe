#include "ui_theme.h"

#include "display_settings_policy.h"
#include "settings_store.h"

namespace {

void style_button_base(lv_obj_t* button) {
    lv_obj_set_style_radius(button, 12, 0);
    lv_obj_set_style_shadow_width(button, 0, 0);
    lv_obj_set_style_outline_width(button, 0, 0);
    lv_obj_set_style_border_width(button, 2, 0);
    lv_obj_set_style_border_side(button, LV_BORDER_SIDE_FULL, 0);
    lv_obj_set_style_border_opa(button, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_opa(button, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(button, ui_theme_black(), 0);
    lv_obj_set_style_bg_color(button, ui_theme_surface_subtle(), LV_STATE_PRESSED);
    lv_obj_add_flag(button, LV_OBJ_FLAG_PRESS_LOCK);
    lv_obj_set_ext_click_area(button, amoled::EXT_CLICK_AREA);
}

}  // namespace

lv_color_t ui_theme_black() {
    return lv_color_hex(amoled::COLOR_CANVAS);
}

lv_color_t ui_theme_surface_subtle() {
    return lv_color_hex(amoled::COLOR_SURFACE_SUBTLE);
}

lv_color_t ui_theme_surface_card() {
    return lv_color_hex(amoled::COLOR_SURFACE_CARD);
}

lv_color_t ui_theme_surface_border() {
    return lv_color_hex(amoled::COLOR_SURFACE_BORDER);
}

lv_color_t ui_theme_white() {
    return ui_theme_text_primary();
}

lv_color_t ui_theme_text_primary() {
    const DisplaySettings settings = settings_store_snapshot();
    return lv_color_hex(settings.top_text_rgb);
}

lv_color_t ui_theme_text_secondary() {
    return ui_theme_text_primary();
}

lv_color_t ui_theme_text_muted() {
    return ui_theme_text_primary();
}

lv_color_t ui_theme_accent() {
    const DisplaySettings settings = settings_store_snapshot();
    return lv_color_hex(settings.bottom_text_rgb);
}

lv_color_t ui_theme_text_on_accent() {
    return ui_theme_black();
}

lv_color_t ui_theme_error() {
    return lv_color_hex(amoled::COLOR_ACCENT_DANGER);
}

void ui_theme_style_card(lv_obj_t* card) {
    if (!card) return;
    lv_obj_set_style_bg_color(card, ui_theme_surface_card(), 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(card, ui_theme_surface_border(), 0);
    lv_obj_set_style_border_width(card, 1, 0);
    lv_obj_set_style_radius(card, amoled::CARD_RADIUS, 0);
    lv_obj_set_style_pad_all(card, 14, 0);
    lv_obj_set_style_shadow_width(card, 0, 0);
}

void ui_theme_style_outline_button(lv_obj_t* button, lv_color_t color) {
    if (!button) return;
    style_button_base(button);
    lv_obj_set_style_border_color(button, color, 0);
    lv_obj_set_style_text_color(button, color, 0);
    lv_obj_set_style_border_color(button, ui_theme_text_primary(), LV_STATE_PRESSED);
    lv_obj_set_style_text_color(button, ui_theme_text_primary(), LV_STATE_PRESSED);
}

void ui_theme_style_filled_button(lv_obj_t* button, lv_color_t color) {
    if (!button) return;
    style_button_base(button);
    lv_obj_set_style_bg_color(button, color, 0);
    lv_obj_set_style_border_color(button, color, 0);
    lv_obj_set_style_text_color(button, ui_theme_black(), 0);
    lv_obj_set_style_bg_color(button, color, LV_STATE_PRESSED);
    lv_obj_set_style_border_color(button, ui_theme_black(), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(button, 2, LV_STATE_PRESSED);
    lv_obj_set_style_text_color(button, ui_theme_black(), LV_STATE_PRESSED);
}

