#include "ui_settings.h"

#include "cycle_engine.h"
#include "display.h"
#include "display_settings_policy.h"
#include "hande_settings.h"
#include "settings_store.h"
#include "ui_touch.h"
#include "wifi_manager.h"

#include <Arduino.h>
#include <lvgl.h>

#include <cstdio>
#include <cstring>

// MemoFrame's settings as rows of the shared Settings screen. Storage stays settings_store
// (DisplaySettings, NVS "mf_display"), with the same ranges as the Web Manager (web_server.cpp
// handle_display_settings): brightness 10..100 %, night hours 0..23, idle screen off 1..8 h.
//
// A change is staged and saved 600 ms after the last one (and when Settings closes), so dragging the brightness
// slider does not write NVS on every step; the slider previews its level on the panel straight away.

namespace {

constexpr uint32_t kSaveDelayMs = 600;
constexpr uint32_t kWebRefreshMs = 500;
constexpr uint32_t kTextPrimary = 0xF2F5F8;
constexpr uint32_t kTextSecondary = 0xD0D7DE;
constexpr uint32_t kTextMuted = 0x9DA7B5;

DisplaySettings s_pending{};
bool s_pending_dirty = false;
bool s_display_dirty = false;
bool s_save_failed = false;  // the last save did not reach NVS: Settings says so (no silent revert)
lv_timer_t* s_save_timer = nullptr;

// ---- staged DisplaySettings ------------------------------------------------------------------------------

DisplaySettings current() { return s_pending_dirty ? s_pending : settings_store_snapshot(); }

void save_now() {
    if (!s_pending_dirty) return;
    // Merge into the latest stored record: only the fields this screen edits, so a Web Manager change to
    // colours or timezone in the meantime is kept.
    DisplaySettings merged = settings_store_snapshot();
    merged.brightness = s_pending.brightness;
    merged.night_dim_enabled = s_pending.night_dim_enabled;
    merged.night_start_hour = s_pending.night_start_hour;
    merged.night_end_hour = s_pending.night_end_hour;
    merged.screen_off_4h_idle = s_pending.screen_off_4h_idle;
    merged.screen_off_idle_hours = s_pending.screen_off_idle_hours;
    merged.hud_auto_hide = s_pending.hud_auto_hide;
    merged.global_transition = s_pending.global_transition;
    s_pending_dirty = false;
    s_save_failed = !settings_store_update(display_settings_policy::sanitize(merged));
    if (s_save_failed) Serial.println("[SETTINGS] Display settings were not saved");
    s_display_dirty = true;  // the policy re-applies brightness from the saved values (night dim, idle)
    // Show the stored values (the old ones after a failure) and the "Not saved" row at once.
    if (hande_settings_is_open()) hande_settings_refresh();
}

bool save_failed() { return s_save_failed; }
const char* save_failed_text(char* buf, size_t len) {
    snprintf(buf, len, "%s", "Storage error, try again");
    return buf;
}

void on_save_timer(lv_timer_t* timer) {
    save_now();
    lv_timer_pause(timer);
}

void stage(const DisplaySettings& value) {
    s_pending = value;
    s_pending_dirty = true;
    if (!s_save_timer) {
        s_save_timer = lv_timer_create(on_save_timer, kSaveDelayMs, nullptr);
    }
    lv_timer_reset(s_save_timer);
    lv_timer_resume(s_save_timer);
}

// ---- DISPLAY -------------------------------------------------------------------------------------------

int32_t brightness_percent_get() { return (static_cast<int32_t>(current().brightness) * 100 + 127) / 255; }
void brightness_percent_set(int32_t percent) {
    // Same conversion as the Web Manager.
    int32_t level = (percent * 255 + 50) / 100;
    if (level < display_settings_policy::kMinimumBrightness) level = display_settings_policy::kMinimumBrightness;
    if (level > 255) level = 255;
    DisplaySettings s = current();
    s.brightness = static_cast<uint8_t>(level);
    stage(s);
    display_set_brightness(s.brightness);  // live preview; the policy takes over after the save
}
const char* percent_text(int32_t v, char* buf, size_t len) {
    snprintf(buf, len, "%ld%%", static_cast<long>(v));
    return buf;
}

bool night_dim_get() { return current().night_dim_enabled; }
void night_dim_set(bool on) {
    DisplaySettings s = current();
    s.night_dim_enabled = on;
    stage(s);
}
int32_t night_start_get() { return current().night_start_hour; }
void night_start_set(int32_t hour) {
    DisplaySettings s = current();
    s.night_start_hour = static_cast<uint8_t>(hour);
    stage(s);
}
int32_t night_end_get() { return current().night_end_hour; }
void night_end_set(int32_t hour) {
    DisplaySettings s = current();
    s.night_end_hour = static_cast<uint8_t>(hour);
    stage(s);
}
const char* hour_text(int32_t v, char* buf, size_t len) {
    snprintf(buf, len, "%02ld:00", static_cast<long>(v));
    return buf;
}

bool idle_off_get() { return current().screen_off_4h_idle; }
void idle_off_set(bool on) {
    DisplaySettings s = current();
    s.screen_off_4h_idle = on;
    stage(s);
}
int32_t idle_hours_get() { return current().screen_off_idle_hours; }
void idle_hours_set(int32_t hours) {
    DisplaySettings s = current();
    s.screen_off_idle_hours = static_cast<uint8_t>(hours);
    stage(s);
}
const char* hours_text(int32_t v, char* buf, size_t len) {
    snprintf(buf, len, "%ld h", static_cast<long>(v));
    return buf;
}

// ---- CLOCK & HUD -----------------------------------------------------------------------------------------

bool hud_auto_hide_get() { return current().hud_auto_hide; }
void hud_auto_hide_set(bool on) {
    DisplaySettings s = current();
    s.hud_auto_hide = on;
    stage(s);
}

// ---- MEMOFRAME -------------------------------------------------------------------------------------------

const char* const kTransitions[] = {"Crossfade", "Slide", "Instant"};  // TransitionType order
int32_t transition_get() {
    const TransitionType t = current().global_transition;
    return display_settings_policy::transition_valid(t) ? static_cast<int32_t>(t) : 0;
}
void transition_set(int32_t index) {
    DisplaySettings s = current();
    s.global_transition = static_cast<TransitionType>(index);
    stage(s);
}

bool web_get() { return wifi_web_is_active(); }

// The QR code, status and address of the Web Manager, as the old device menu showed them.
struct WebView {
    lv_obj_t* qr;
    lv_obj_t* hint;
    lv_obj_t* info;
    lv_obj_t* url;
    lv_timer_t* timer;
    bool last_active;
    bool force_refresh;
    char last_payload[256];
};
WebView s_web{};

void web_update() {
    if (!s_web.hint) return;
    const WifiWebMode mode = wifi_web_mode();
    const bool active = wifi_web_is_active();
    const bool ready = mode == WifiWebMode::LAN || mode == WifiWebMode::HOTSPOT;

    char payload[sizeof(s_web.last_payload)] = {};
    const bool has_payload = ready && wifi_web_get_qr_payload(payload, sizeof(payload));
#if LV_USE_QRCODE
    if (has_payload && std::strcmp(payload, s_web.last_payload) != 0) {
        if (lv_qrcode_update(s_web.qr, payload, std::strlen(payload)) == LV_RESULT_OK) {
            std::strncpy(s_web.last_payload, payload, sizeof(s_web.last_payload) - 1);
            s_web.last_payload[sizeof(s_web.last_payload) - 1] = '\0';
        }
    }
    if (has_payload) lv_obj_remove_flag(s_web.qr, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(s_web.qr, LV_OBJ_FLAG_HIDDEN);
#endif
    if (has_payload) lv_obj_add_flag(s_web.hint, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_remove_flag(s_web.hint, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(s_web.hint, active ? "Preparing your local connection..."
                                         : "Wi-Fi stays off until you start Web Manager.");

    if (active || mode == WifiWebMode::ERROR) {  // ERROR: the info says why the session stopped
        char info[192] = {};
        wifi_web_get_info(info, sizeof(info));
        lv_label_set_text(s_web.info, info);
        lv_obj_remove_flag(s_web.info, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(s_web.info, LV_OBJ_FLAG_HIDDEN);
    }
    if (ready) {
        char url[96] = {};
        std::snprintf(url, sizeof(url), "Open  http://%s", wifi_get_ip());
        lv_label_set_text(s_web.url, url);
        lv_obj_set_style_text_color(s_web.url, lv_color_hex(settings_store_snapshot().bottom_text_rgb), 0);
        lv_obj_remove_flag(s_web.url, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(s_web.url, LV_OBJ_FLAG_HIDDEN);
    }

    // The Web Manager switch follows the real state (a start can fail; the web page can stop it).
    if (active != s_web.last_active || s_web.force_refresh) {
        s_web.last_active = active;
        s_web.force_refresh = false;
        hande_settings_refresh();
    }
}

void web_set(bool on) {
    if (on) wifi_web_open();
    else wifi_web_close();
    s_web.force_refresh = true;
    web_update();
}

void on_web_timer(lv_timer_t*) { web_update(); }

void on_web_view_deleted(lv_event_t*) {
    if (s_web.timer) lv_timer_delete(s_web.timer);
    s_web = WebView{};
}

lv_obj_t* web_label(lv_obj_t* parent, const lv_font_t* font, uint32_t rgb, lv_label_long_mode_t mode) {
    lv_obj_t* label = lv_label_create(parent);
    lv_obj_set_width(label, LV_PCT(100));
    lv_label_set_long_mode(label, mode);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(rgb), 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(label, "");
    return label;
}

void build_web_view(lv_obj_t* box) {
    if (s_web.timer) lv_timer_delete(s_web.timer);
    s_web = WebView{};
    lv_obj_set_flex_align(box, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
#if LV_USE_QRCODE
    s_web.qr = lv_qrcode_create(box);
    lv_qrcode_set_size(s_web.qr, 200);
    lv_qrcode_set_dark_color(s_web.qr, lv_color_hex(0x000000));
    lv_qrcode_set_light_color(s_web.qr, lv_color_hex(0xFFFFFF));
    lv_qrcode_set_quiet_zone(s_web.qr, true);
    lv_obj_add_flag(s_web.qr, LV_OBJ_FLAG_HIDDEN);
#endif
    s_web.hint = web_label(box, &lv_font_montserrat_16, kTextMuted, LV_LABEL_LONG_WRAP);
    s_web.info = web_label(box, &lv_font_montserrat_16, kTextSecondary, LV_LABEL_LONG_WRAP);
    s_web.url = web_label(box, &lv_font_montserrat_20, kTextPrimary, LV_LABEL_LONG_DOT);
    lv_obj_add_event_cb(box, on_web_view_deleted, LV_EVENT_DELETE, nullptr);
    s_web.last_active = wifi_web_is_active();
    s_web.timer = lv_timer_create(on_web_timer, kWebRefreshMs, nullptr);
    web_update();
}

// ---- summaries (second line of each hub tile; ASCII only: the built-in fonts have no other glyphs) ------------

const char* display_summary(char* buf, size_t len) {
    if (night_dim_get()) {
        snprintf(buf, len, "%ld%%, night %02ld-%02ld", static_cast<long>(brightness_percent_get()),
                 static_cast<long>(night_start_get()), static_cast<long>(night_end_get()));
    } else {
        snprintf(buf, len, "%ld%%, night off", static_cast<long>(brightness_percent_get()));
    }
    return buf;
}
const char* clock_summary(char*, size_t) { return hud_auto_hide_get() ? "Hides after 5 s" : "Always shown"; }
const char* transitions_summary(char*, size_t) {
    const int32_t i = transition_get();
    return i >= 0 && i < 3 ? kTransitions[i] : "";
}
const char* web_summary(char*, size_t) { return web_get() ? "On" : "Off"; }
// MemoFrame keeps the radio off on purpose until Web Manager starts it: say so instead of "Not connected".
// nullptr while a session runs, so the shared page shows the network name (or "Not connected") as usual.
const char* wifi_state_text() {
    switch (wifi_web_mode()) {
        case WifiWebMode::OFF:
        case WifiWebMode::STOPPING:
            return "Off";
        case WifiWebMode::STARTING:
            return "Connecting...";
        default:
            return nullptr;
    }
}

// ---- tables --------------------------------------------------------------------------------------------

const HandeSettingsRow kTransitionRows[] = {
    hande_row_choice("Transition", kTransitions, 3, transition_get, transition_set),
};
const HandeSettingsSection kTransitionSections[] = {
    {nullptr, kTransitionRows, sizeof(kTransitionRows) / sizeof(kTransitionRows[0])},
};
const HandeSettingsPage kTransitionPage = {"Transitions", kTransitionSections, 1};

bool can_setup() { return !wifi_web_is_active(); }
void open_setup() {
    if (!wifi_web_is_active()) {
        wifi_web_open(true);
        web_update();
    }
}
const HandeSettingsRow kWebRows[] = {
    hande_row_toggle("Web Manager", web_get, web_set, "Manage cards and colours from your phone"),
    hande_row_custom("", build_web_view),
    hande_row_when(hande_row_action("Set up Wi-Fi", open_setup, "Start a private hotspot to manage your saved networks?"), can_setup),
};
const HandeSettingsSection kWebSections[] = {
    {nullptr, kWebRows, sizeof(kWebRows) / sizeof(kWebRows[0])},
};
const HandeSettingsPage kWebPage = {"Web Manager", kWebSections, 1};

const HandeSettingsTile kTiles[] = {
    {LV_SYMBOL_COPY, "Transitions", &kTransitionPage, transitions_summary},
    {LV_SYMBOL_UPLOAD, "Web Manager", &kWebPage, web_summary},
};

const HandeSettingsRow kBrightnessRows[] = {
    hande_row_when(hande_row_info("Not saved", save_failed_text), save_failed),
    hande_row_slider("Brightness", 10, 100, brightness_percent_get, brightness_percent_set, percent_text),
};
const HandeSettingsRow kNightRows[] = {
    hande_row_toggle("Dim at night", night_dim_get, night_dim_set, "A quarter of the brightness at night"),
    hande_row_when(hande_row_stepper("Starts", 0, 23, 1, night_start_get, night_start_set, hour_text), night_dim_get),
    hande_row_when(hande_row_stepper("Ends", 0, 23, 1, night_end_get, night_end_set, hour_text), night_dim_get),
};
const HandeSettingsRow kSleepRows[] = {
    hande_row_toggle("Screen off when idle", idle_off_get, idle_off_set, "Touch once to wake"),
    hande_row_when(hande_row_stepper("Screen off after", display_settings_policy::kMinimumIdleScreenOffHours,
                                     display_settings_policy::kMaximumIdleScreenOffHours, 1, idle_hours_get,
                                     idle_hours_set, hours_text),
                   idle_off_get),
};
const HandeSettingsSection kDisplaySections[] = {
    {nullptr, kBrightnessRows, sizeof(kBrightnessRows) / sizeof(kBrightnessRows[0])},
    {HANDE_SETTINGS_NIGHT, kNightRows, sizeof(kNightRows) / sizeof(kNightRows[0])},
    {HANDE_SETTINGS_SLEEP, kSleepRows, sizeof(kSleepRows) / sizeof(kSleepRows[0])},
};
const HandeSettingsPage kDisplayPage = {"Display", kDisplaySections, 3};

const HandeSettingsRow kHudRows[] = {
    hande_row_toggle("Auto-hide HUD", hud_auto_hide_get, hud_auto_hide_set, "Hide clock and deck info after 5 s"),
};
const HandeSettingsSection kClockSections[] = {
    {HANDE_SETTINGS_HUD, kHudRows, sizeof(kHudRows) / sizeof(kHudRows[0])},
};
const HandeSettingsPage kClockPage = {"Clock & HUD", kClockSections, 1};

void on_open() {
    s_pending_dirty = false;
    cycle_engine_set_paused(true);
}

void on_close() {
    save_now();
    if (s_save_timer) lv_timer_pause(s_save_timer);
    cycle_engine_set_paused(false);
    ui_touch_note_activity();
}

}  // namespace

void ui_settings_open() {
    if (hande_settings_is_open()) return;
    HandeSettingsConfig config{};
    config.app_name = "MemoFrame";
    config.accent = settings_store_snapshot().bottom_text_rgb & 0xFFFFFFU;  // ui_theme_accent()
    config.tiles = kTiles;
    config.tile_count = sizeof(kTiles) / sizeof(kTiles[0]);
    config.display = &kDisplayPage;
    config.display_summary = display_summary;
    config.clock = &kClockPage;
    config.clock_summary = clock_summary;
    config.wifi_connected = wifi_is_connected;
    config.wifi_ssid = wifi_get_ssid;
    config.wifi_rssi = wifi_get_rssi;
    config.wifi_ip = wifi_get_ip;
    config.wifi_state_text = wifi_state_text;
    config.on_open = on_open;
    config.on_close = on_close;
    hande_settings_open(config);
}

bool ui_settings_take_display_dirty() {
    const bool dirty = s_display_dirty;
    s_display_dirty = false;
    return dirty;
}
