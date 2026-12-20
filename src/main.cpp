#include <Arduino.h>
#include <lvgl.h>

#include "display.h"
#include "fonts.h"
#include "library_store.h"
#include "cycle_engine.h"
#include "ui_touch.h"
#include "hande_settings.h"
#include "ui_settings.h"
#include "ui_status.h"
#include "wifi_manager.h"
#include "web_server.h"
#include "version.h"
#include "settings_store.h"
#include "display_settings_policy.h"
#include "orientation_manager.h"
#include "hande_orientation.h"
#include "battery_manager.h"
#include "factory_reset.h"
#include "hande_system_menu.h"
#include "hande_time.h"
#include "hande_time_policy.h"
#include "splash_screen.h"
#include "ui_theme.h"

#include <time.h>

namespace {

uint32_t s_applied_settings_generation = 0;
uint32_t s_next_display_policy_ms = 0;
uint8_t s_applied_brightness = 0xFF;
bool s_menu_paused_cycle = false;

// System Menu hooks (all called on this LVGL-owning loop task).
void menu_wake_display() {
    if (display_is_sleeping()) display_set_sleep(false);
    ui_touch_note_activity();  // keeps idle dimming and screen sleep away
}

void menu_on_open() {
    // Settings and the full-screen clock already pause the cycle and resume it
    // when they close; only pause when nobody else owns it.
    s_menu_paused_cycle = !hande_settings_is_open() && !ui_status_clock_is_open();
    if (s_menu_paused_cycle) cycle_engine_set_paused(true);
}

void menu_on_close() {
    if (s_menu_paused_cycle) cycle_engine_set_paused(false);
    s_menu_paused_cycle = false;
}

void system_menu_start() {
    HandeSystemMenuConfig config{};
    config.app_name = "MemoFrame";
    config.accent = settings_store_snapshot().bottom_text_rgb;  // ui_theme_accent()
    config.reset_text = "Erases MemoFrame cards and settings.\nAlso removes saved Wi-Fi.";
    config.factory_reset = memoframe_factory_reset;
    config.wake_display = menu_wake_display;
    // Web reset requests only display the local confirmation page.
    config.busy = factory_reset_is_active;
    config.on_open = menu_on_open;
    config.on_close = menu_on_close;
    hande_system_menu_init(config);
}

void apply_display_policy(bool force) {
    const uint32_t now_ms = millis();
    if (!force && static_cast<int32_t>(now_ms - s_next_display_policy_ms) < 0) {
        return;
    }
    s_next_display_policy_ms = now_ms + 250;

    uint32_t generation = 0;
    const DisplaySettings settings = settings_store_snapshot(&generation);
    // A Settings change set the panel itself (brightness preview) or was just saved: re-apply.
    if (ui_settings_take_display_dirty()) force = true;
    if (force || generation != s_applied_settings_generation) {
        cycle_engine_set_text_colors(settings.top_text_rgb,
                                     settings.bottom_text_rgb);
        cycle_engine_set_global_transition(settings.global_transition);
        // The accent is the bottom text colour, which the Web Manager can change.
        hande_system_menu_set_accent(settings.bottom_text_rgb);
        hande_settings_set_accent(settings.bottom_text_rgb);
        s_applied_settings_generation = generation;
    }

    bool time_valid = false;
    uint8_t local_hour = 0;
    struct tm local_time{};
    if (hande_time_local(&local_time)) {  // shared clock + zone; no local time = no night dim
        local_hour = static_cast<uint8_t>(local_time.tm_hour);
        time_valid = true;
    }

    const uint32_t idle_ms = now_ms - ui_touch_get_last_touch_ms();
    uint8_t brightness = display_settings_policy::effective_brightness(
        settings, time_valid, local_hour, idle_ms);
    if (hande_system_menu_active() && brightness < display_settings_policy::kMinimumBrightness) {
        brightness = display_settings_policy::kMinimumBrightness;
    }
    if (brightness == 0 && !display_is_sleeping()) {
        // Idle screen-off is a real sleep: the touch that wakes the panel only wakes it (ui_touch.cpp).
        display_set_sleep(true);
        s_applied_brightness = 0;
        return;
    }
    if (force || brightness != s_applied_brightness) {
        display_set_brightness(brightness);
        s_applied_brightness = brightness;
    }
}

void apply_screen_sleep_policy() {
    const DisplaySettings settings = settings_store_snapshot();
    if (settings.sleep_timeout_s > 0 && !display_is_sleeping() &&
        !hande_settings_is_open() && !hande_system_menu_active()) {
        const uint32_t timeout_ms =
            static_cast<uint32_t>(settings.sleep_timeout_s) * 1000U;
        if (millis() - ui_touch_get_last_touch_ms() > timeout_ms) {
            display_set_sleep(true);
        }
    }
}

}  // namespace

void setup() {
    Serial.begin(115200);
    delay(400);
    Serial.printf("\n========================================\n");
    Serial.printf("  MemoFrame v%s (build %u)\n", FIRMWARE_VERSION_STRING, FIRMWARE_BUILD_NUMBER);
    Serial.printf("  PSRAM Free: %u bytes\n", (unsigned)ESP.getFreePsram());
    Serial.printf("========================================\n\n");

    // 2. Hardware display & font subsystems
    if (!display_init()) {
        Serial.println("[BOOT] Display init failed!");
        delay(1000);
        esp_restart();
    }

    hande_orientation_restore_saved();

    fonts_init();

    splash_screen_show();
    splash_screen_update("Loading library...", 25);

    // 3. Storage and library loading
    library_store_init();
    splash_screen_update("Preparing cards...", 65);

    // 4. UI Screen and Components
    lv_obj_t* scr = lv_screen_active();
    lv_obj_set_style_bg_color(scr, ui_theme_black(), 0);
    // The slide transition moves the card container off-screen (x = +-480): a scrollable screen would draw a
    // scroll bar along the bottom edge while it does.
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scrollbar_mode(scr, LV_SCROLLBAR_MODE_OFF);

    cycle_engine_init(scr);
    ui_status_init(scr);

    // 5. Touch input driver
    ui_touch_init(display_get_disp());
    battery_manager_init();
    orientation_init();

    // Full display management is web-first. Load the persisted POD settings
    // here and apply them only from the LVGL-owning Arduino loop core.
    settings_store_init();
    hande_time_begin();
    // One-time migration: the browser offset an older MemoFrame saved (minutes west, INT16_MAX = never sent).
    int32_t migrated_offset_s = 0;
    if (hande_time_policy::migrate_west_minutes(settings_store_snapshot().timezone_offset_minutes,
                                                &migrated_offset_s)) {
        hande_time_migrate_offset(migrated_offset_s);
    }
    system_menu_start();
    apply_display_policy(true);

    // 6. Network & Web Manager. Ensure radio is off during normal display
    // operation before splash screen completes so no flash or radio operations
    // stall the transition to the main screen.
    if (!wifi_begin()) {
        Serial.println("[BOOT] Wi-Fi manager unavailable (display remains offline)");
    }

    Serial.println("[BOOT] MemoFrame startup completed successfully\n");

    splash_screen_update("Ready", 100);
    splash_screen_finish(true, 600);

    // Ensure the first card starts dwelling freshly from the moment splash is dismissed
    cycle_engine_reset_dwell();
}

void loop() {
    if (take_reset_request() && !hande_system_menu_active()) hande_system_menu_open_reset();
    hande_system_menu_tick();  // BOOT hold; before lv_timer_handler(), every ~5 ms pass
    lv_timer_handler();
    cycle_engine_tick();
    ui_status_tick();
    orientation_tick();
    battery_manager_tick();
    hande_time_loop();  // RTC write after an SNTP answer
    static bool was_sleeping = false;
    const bool now_sleeping = display_is_sleeping();
    if (was_sleeping && !now_sleeping) {
        apply_display_policy(true);
    }
    was_sleeping = now_sleeping;
    apply_screen_sleep_policy();
    apply_display_policy(false);
    delay(5);
}
