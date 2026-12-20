#include "ui_status.h"

#include "battery_manager.h"
#include "cycle_engine.h"
#include "fonts.h"
#include "hande_settings.h"
#include "hande_time.h"
#include "settings_store.h"
#include "ui_settings.h"
#include "ui_theme.h"
#include "wifi_manager.h"

#include <WiFi.h>
#include <time.h>

namespace {

constexpr uint32_t kHudTimeoutMs = 5000;

constexpr int32_t HUD_H = 60;
constexpr int32_t CLOCK_X = 36;
constexpr int32_t CLOCK_W = 104;
// The Settings gear owns the top-right corner (x >= 392 incl. its touch margin): battery sits left of it.
constexpr int32_t DATE_X = 144;
constexpr int32_t DATE_W = 140;
constexpr int32_t DATE_Y = 20;
constexpr int32_t DATE_H = 24;
constexpr int32_t DATE_X_TWO_LINES = 140;  // 140..300: clear of the clock and of "Battery --"
constexpr int32_t DATE_W_TWO_LINES = 160;
constexpr int32_t DATE_Y_TWO_LINES = 10;  // "Open Web Manager"
constexpr int32_t DATE_H_TWO_LINES = 42;
constexpr int32_t BATTERY_X = 288;
constexpr int32_t BATTERY_W = 96;

lv_obj_t* s_top_bar = nullptr;
lv_obj_t* s_bottom_bar = nullptr;
lv_obj_t* s_time = nullptr;
lv_obj_t* s_date = nullptr;
lv_obj_t* s_battery = nullptr;
lv_obj_t* s_deck = nullptr;
lv_obj_t* s_position = nullptr;
lv_obj_t* s_wifi = nullptr;
lv_obj_t* s_gear = nullptr;  // Settings: shown and hidden with the HUD

lv_obj_t* s_clock_overlay = nullptr;
lv_obj_t* s_clock_time = nullptr;
lv_obj_t* s_clock_date = nullptr;
lv_obj_t* s_clock_battery = nullptr;
lv_obj_t* s_clock_hint = nullptr;

bool s_hud_visible = false;
bool s_clock_open = false;
bool s_low_battery = false;
bool s_charging = false;
uint32_t s_hide_at_ms = 0;
uint32_t s_last_check_ms = 0;

void set_hidden(lv_obj_t* object, bool hidden) {
    if (!object) return;
    if (hidden) lv_obj_add_flag(object, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_remove_flag(object, LV_OBJ_FLAG_HIDDEN);
}

bool local_time_now(struct tm* out) {
    return out && hande_time_local(out);  // false = clock or time zone unknown
}

void apply_hud_visibility() {
    set_hidden(s_top_bar, !s_hud_visible);
    set_hidden(s_bottom_bar, !s_hud_visible);
    set_hidden(s_time, !s_hud_visible);
    set_hidden(s_date, !s_hud_visible);
    set_hidden(s_deck, !s_hud_visible);
    set_hidden(s_position, !s_hud_visible);
    set_hidden(s_wifi, !s_hud_visible);
    set_hidden(s_gear, !s_hud_visible);
    // Critical battery state and charging remain visible even when normal chrome is hidden.
    set_hidden(s_battery, !(s_hud_visible || s_low_battery || s_charging));

    cycle_engine_set_hud_visible(s_hud_visible);
}

lv_obj_t* make_bar(lv_obj_t* parent, int32_t height, lv_align_t align) {
    lv_obj_t* bar = lv_obj_create(parent);
    lv_obj_set_size(bar, 480, height);
    lv_obj_align(bar, align, 0, 0);
    lv_obj_set_style_bg_color(bar, ui_theme_black(), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(bar, 0, 0);
    lv_obj_set_style_radius(bar, 0, 0);
    lv_obj_set_style_pad_all(bar, 0, 0);
    lv_obj_set_style_shadow_width(bar, 0, 0);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_CLICKABLE);
    return bar;
}

lv_obj_t* make_label(lv_obj_t* parent, lv_align_t align, int32_t x, int32_t y) {
    lv_obj_t* label = lv_label_create(parent);
    lv_obj_align(label, align, x, y);
    lv_obj_set_style_text_font(label, font_get(15), 0);
    lv_obj_set_style_text_color(label, ui_theme_white(), 0);
    lv_obj_clear_flag(label, LV_OBJ_FLAG_CLICKABLE);
    return label;
}

static char s_last_time[16] = "";
static char s_last_date[32] = "";
static char s_last_battery[24] = "";
static char s_last_deck[24] = "";
static char s_last_position[16] = "";
static char s_last_wifi[24] = "";

void refresh_labels() {
    const lv_color_t accent = ui_theme_accent();
    struct tm local{};
    const bool time_valid = local_time_now(&local);
    char time_buf[16] = "--:--";
    char date_buf[32] = "Open Web Manager";
    if (time_valid) {
        strftime(time_buf, sizeof(time_buf), "%H:%M", &local);
        strftime(date_buf, sizeof(date_buf), "%a, %b %d", &local);
    }
    if (strcmp(s_last_time, time_buf) != 0) {
        strncpy(s_last_time, time_buf, sizeof(s_last_time) - 1);
        lv_label_set_text(s_time, time_buf);
        if (s_clock_time) lv_label_set_text(s_clock_time, time_buf);
    }
    if (strcmp(s_last_date, date_buf) != 0) {
        strncpy(s_last_date, date_buf, sizeof(s_last_date) - 1);
        // The no-time hint is wider than the date slot: two centred lines in the 60 px bar instead of "...".
        lv_label_set_long_mode(s_date, time_valid ? LV_LABEL_LONG_DOT : LV_LABEL_LONG_WRAP);
        lv_obj_set_pos(s_date, time_valid ? DATE_X : DATE_X_TWO_LINES, time_valid ? DATE_Y : DATE_Y_TWO_LINES);
        lv_obj_set_size(s_date, time_valid ? DATE_W : DATE_W_TWO_LINES, time_valid ? DATE_H : DATE_H_TWO_LINES);
        lv_label_set_text(s_date, date_buf);
        if (s_clock_date) lv_label_set_text(s_clock_date, date_buf);
    }

    const BatteryStatus battery = battery_manager_snapshot();
    char battery_buf[24] = "Battery --";
    s_low_battery = false;
    s_charging = false;
    if (battery.available && battery.present && battery.percent >= 0) {
        // Bolt from the Montserrat symbol range (the battery labels use lv_font_montserrat_16).
        snprintf(battery_buf, sizeof(battery_buf), "%s%d%%",
                 battery.charging ? LV_SYMBOL_CHARGE " " : "",
                 static_cast<int>(battery.percent));
        s_charging = battery.charging;
        s_low_battery = battery.percent <= 10 && !battery.external_power;
    } else if (battery.available && battery.external_power) {
        snprintf(battery_buf, sizeof(battery_buf), "USB power");
    }
    if (strcmp(s_last_battery, battery_buf) != 0) {
        strncpy(s_last_battery, battery_buf, sizeof(s_last_battery) - 1);
        lv_label_set_text(s_battery, battery_buf);
        if (s_clock_battery) lv_label_set_text(s_clock_battery, battery_buf);
    }
    const lv_color_t battery_color = s_low_battery
        ? ui_theme_error() : ui_theme_text_secondary();
    lv_obj_set_style_text_color(s_battery, battery_color, 0);
    if (s_clock_battery) lv_obj_set_style_text_color(s_clock_battery, battery_color, 0);

    CycleEngineStatus engine{};
    cycle_engine_get_status(&engine);
    char deck_buf[24] = {};
    snprintf(deck_buf, sizeof(deck_buf), "%.18s",
             engine.section_name[0] ? engine.section_name : "No deck");
    if (strcmp(s_last_deck, deck_buf) != 0) {
        strncpy(s_last_deck, deck_buf, sizeof(s_last_deck) - 1);
        lv_label_set_text(s_deck, deck_buf);
    }

    char pos_buf[16] = {};
    snprintf(pos_buf, sizeof(pos_buf), "%u/%u",
             static_cast<unsigned>(engine.card_position),
             static_cast<unsigned>(engine.card_count));
    if (strcmp(s_last_position, pos_buf) != 0) {
        strncpy(s_last_position, pos_buf, sizeof(s_last_position) - 1);
        lv_label_set_text(s_position, pos_buf);
    }

    char wifi_buf[24] = {};
    if (wifi_web_mode() == WifiWebMode::HOTSPOT) {
        snprintf(wifi_buf, sizeof(wifi_buf), "Wi-Fi hotspot");  // no station link: no signal to show
        lv_obj_set_style_text_color(s_wifi, accent, 0);
    } else if (wifi_is_connected()) {
        snprintf(wifi_buf, sizeof(wifi_buf), "Wi-Fi %d", WiFi.RSSI());
        lv_obj_set_style_text_color(s_wifi, accent, 0);
    } else {
        snprintf(wifi_buf, sizeof(wifi_buf), "Offline");
        lv_obj_set_style_text_color(s_wifi, ui_theme_error(), 0);
    }
    if (strcmp(s_last_wifi, wifi_buf) != 0) {
        strncpy(s_last_wifi, wifi_buf, sizeof(s_last_wifi) - 1);
        lv_label_set_text(s_wifi, wifi_buf);
    }

    lv_obj_set_style_text_color(s_time, accent, 0);
    lv_obj_set_style_text_color(s_date, ui_theme_text_primary(), 0);
    lv_obj_set_style_text_color(s_deck, accent, 0);
    lv_obj_set_style_text_color(s_position, ui_theme_text_secondary(), 0);
    if (s_clock_time) lv_obj_set_style_text_color(s_clock_time, accent, 0);
    if (s_clock_date) lv_obj_set_style_text_color(s_clock_date, ui_theme_text_primary(), 0);
    if (s_clock_hint) lv_obj_set_style_text_color(s_clock_hint, ui_theme_text_muted(), 0);
    apply_hud_visibility();
}

}  // namespace

void ui_status_init(lv_obj_t* parent) {
    s_top_bar = make_bar(parent, HUD_H, LV_ALIGN_TOP_MID);
    s_bottom_bar = make_bar(parent, HUD_H, LV_ALIGN_BOTTOM_MID);

    // Single-Row Top Status Bar: Clock (left), Date (center), Battery (right)
    s_time = lv_label_create(parent);
    lv_obj_set_pos(s_time, CLOCK_X, 14);
    lv_obj_set_size(s_time, CLOCK_W, 32);
    lv_obj_set_style_text_font(s_time, font_get_clock(28), 0);
    lv_obj_set_style_text_color(s_time, ui_theme_accent(), 0);
    lv_obj_set_style_text_align(s_time, LV_TEXT_ALIGN_LEFT, 0);
    lv_label_set_long_mode(s_time, LV_LABEL_LONG_CLIP);
    lv_obj_clear_flag(s_time, LV_OBJ_FLAG_CLICKABLE);

    s_date = lv_label_create(parent);
    lv_obj_set_pos(s_date, DATE_X, DATE_Y);
    lv_obj_set_size(s_date, DATE_W, DATE_H);
    lv_obj_set_style_text_font(s_date, font_get_title(16), 0);
    lv_obj_set_style_text_color(s_date, ui_theme_text_primary(), 0);
    lv_obj_set_style_text_align(s_date, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(s_date, LV_LABEL_LONG_DOT);
    lv_obj_clear_flag(s_date, LV_OBJ_FLAG_CLICKABLE);

    s_battery = lv_label_create(parent);
    lv_obj_set_pos(s_battery, BATTERY_X, 20);
    lv_obj_set_size(s_battery, BATTERY_W, 24);
    lv_obj_set_style_text_font(s_battery, &lv_font_montserrat_16, 0);  // has LV_SYMBOL_CHARGE
    lv_obj_set_style_text_color(s_battery, ui_theme_text_secondary(), 0);
    lv_obj_set_style_text_align(s_battery, LV_TEXT_ALIGN_RIGHT, 0);
    lv_label_set_long_mode(s_battery, LV_LABEL_LONG_DOT);
    lv_obj_clear_flag(s_battery, LV_OBJ_FLAG_CLICKABLE);

    // Bottom Status Bar
    s_deck = make_label(
        parent, LV_ALIGN_BOTTOM_LEFT, UI_CORNER_TEXT_INSET, -20);
    s_position = make_label(parent, LV_ALIGN_BOTTOM_MID, 0, -20);
    s_wifi = make_label(
        parent, LV_ALIGN_BOTTOM_RIGHT, -UI_CORNER_TEXT_INSET, -20);

    s_gear = hande_settings_gear_create(parent, ui_settings_open);

    // Full-Screen Dedicated Clock & Date Screen (Overlay)
    s_clock_overlay = lv_obj_create(parent);
    lv_obj_set_size(s_clock_overlay, 480, 480);
    lv_obj_align(s_clock_overlay, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(s_clock_overlay, ui_theme_black(), 0);
    lv_obj_set_style_bg_opa(s_clock_overlay, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_clock_overlay, 0, 0);
    lv_obj_set_style_pad_all(s_clock_overlay, 0, 0);
    lv_obj_set_style_shadow_width(s_clock_overlay, 0, 0);
    lv_obj_clear_flag(s_clock_overlay, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(s_clock_overlay, LV_OBJ_FLAG_CLICKABLE);

    s_clock_time = lv_label_create(s_clock_overlay);
    lv_obj_set_style_text_font(s_clock_time, font_get_clock(76), 0);
    lv_obj_set_style_text_color(s_clock_time, ui_theme_accent(), 0);
    lv_obj_align(s_clock_time, LV_ALIGN_CENTER, 0, -45);

    s_clock_date = make_label(s_clock_overlay, LV_ALIGN_CENTER, 0, 35);
    lv_obj_set_style_text_font(s_clock_date, font_get_title(22), 0);
    lv_obj_set_style_text_color(s_clock_date, ui_theme_text_primary(), 0);

    s_clock_battery = make_label(s_clock_overlay, LV_ALIGN_CENTER, 0, 82);
    lv_obj_set_style_text_font(s_clock_battery, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(s_clock_battery, ui_theme_text_secondary(), 0);

    s_clock_hint = make_label(s_clock_overlay, LV_ALIGN_BOTTOM_MID, 0, -44);
    lv_label_set_text(s_clock_hint, "Long-press or tap to close");
    lv_obj_set_style_text_font(s_clock_hint, font_get(14), 0);
    lv_obj_set_style_text_color(s_clock_hint, ui_theme_text_muted(), 0);

    set_hidden(s_clock_overlay, true);

    refresh_labels();
    const DisplaySettings settings = settings_store_snapshot();
    if (settings.hud_auto_hide) {
        ui_status_hide();
    } else {
        s_hud_visible = true;
        apply_hud_visibility();
    }
}

void ui_status_tick() {
    const uint32_t now = millis();
    const DisplaySettings settings = settings_store_snapshot();
    if (settings.hud_auto_hide) {
        if (s_hud_visible && static_cast<int32_t>(now - s_hide_at_ms) >= 0) {
            ui_status_hide();
        }
    } else {
        if (!s_hud_visible) {
            s_hud_visible = true;
            apply_hud_visibility();
        }
    }
    if (now - s_last_check_ms < 1000) return;
    s_last_check_ms = now;
    refresh_labels();
}

void ui_status_show() {
    if (s_clock_open) return;
    s_hud_visible = true;
    s_hide_at_ms = millis() + kHudTimeoutMs;
    refresh_labels();
}

void ui_status_hide() {
    const DisplaySettings settings = settings_store_snapshot();
    if (!settings.hud_auto_hide) {
        s_hud_visible = true;
        apply_hud_visibility();
        return;
    }
    s_hud_visible = false;
    apply_hud_visibility();
}

bool ui_status_is_visible() {
    return s_hud_visible;
}

bool ui_status_gear_hit(int16_t x, int16_t y) {
    if (!s_gear || lv_obj_has_flag(s_gear, LV_OBJ_FLAG_HIDDEN)) return false;
    lv_area_t area;
    hande_settings_gear_area(&area);
    return x >= area.x1 && x <= area.x2 && y >= area.y1 && y <= area.y2;
}

void ui_status_open_clock() {
    if (!s_clock_overlay) return;
    s_clock_open = true;
    s_hud_visible = false;
    refresh_labels();
    lv_obj_remove_flag(s_clock_overlay, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(s_clock_overlay);
    cycle_engine_set_paused(true);
}

void ui_status_close_clock() {
    if (!s_clock_overlay) return;
    lv_obj_add_flag(s_clock_overlay, LV_OBJ_FLAG_HIDDEN);
    s_clock_open = false;
    cycle_engine_set_paused(false);
    apply_hud_visibility();
}

void ui_status_toggle_clock() {
    if (s_clock_open) ui_status_close_clock();
    else ui_status_open_clock();
}

bool ui_status_clock_is_open() {
    return s_clock_open;
}

void ui_status_handle_tap(int16_t, int16_t) {
    if (s_clock_open) {
        ui_status_close_clock();
        return;
    }
    CycleEngineStatus engine{};
    cycle_engine_get_status(&engine);
    if (engine.has_hidden_answer) {
        cycle_engine_tap();
        return;
    }

    const DisplaySettings settings = settings_store_snapshot();
    if (!s_hud_visible) {
        ui_status_show();
    } else if (settings.hud_auto_hide) {
        ui_status_hide();
    }
}
