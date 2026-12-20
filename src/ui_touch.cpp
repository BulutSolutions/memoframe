#include "ui_touch.h"
#include "cycle_engine.h"
#include "ui_settings.h"
#include "hande_settings.h"
#include "library_store.h"
#include "ui_status.h"
#include "display.h"
#include "splash_screen.h"
#include "hande_system_menu.h"
#include "hande_touch.h"

// MemoFrame's touch over the shared touch pipeline (src/hande_touch.cpp): read on a sampler task,
// raw points to LVGL in order, swipes and taps classified by core as LVGL takes them, with MemoFrame's thresholds
// (ui_interaction_policy.h values), routed here.

namespace {

namespace tp = hande_touch_policy;

bool s_touch_enabled = true;
bool s_gestures_enabled = true;
bool s_is_pressed = false;
uint32_t s_last_touch_ms = 0;

// Long press (>= 600 ms within 25 px) toggles the full-screen clock while the finger is still down.
tp::Point s_press_start{0, 0};
uint32_t s_press_start_ms = 0;
bool s_gesture_handled = false;
bool s_waking_press = false;  // this press woke the panel: it does nothing else until release

tp::GestureConfig make_gestures() {
    tp::GestureConfig g;  // the defaults are MemoFrame's: swipe x > 60, y > 70, dominance 3/2, tap < 450 ms / 30 px
    g.long_press_ms = 0;  // handled below: it depends on the menu state while held
    return g;
}
const tp::GestureConfig kGestures = make_gestures();

void route_gesture(const HandeTouchGesture& g) {
    // Settings is modal: its own list scrolls and its close button closes it; no card gestures.
    if (hande_settings_is_open()) return;
    if (ui_status_clock_is_open()) {
        ui_status_close_clock();
        if (g.type == tp::GestureType::kSwipeDown) ui_settings_open();
        return;
    }
    switch (g.type) {
        case tp::GestureType::kSwipeLeft:
            ui_status_hide();
            cycle_engine_next();
            break;
        case tp::GestureType::kSwipeRight:
            ui_status_hide();
            cycle_engine_prev();
            break;
        case tp::GestureType::kSwipeDown:
            ui_status_hide();
            ui_settings_open();  // the second way in, next to the gear
            break;
        case tp::GestureType::kSwipeUp:
            ui_status_hide();
            library_store_next_section();
            cycle_engine_notify_library_changed();
            break;
        case tp::GestureType::kTap:
            if (ui_status_gear_hit(g.end.x, g.end.y)) break;  // the gear's own click opens Settings
            ui_status_handle_tap(g.end.x, g.end.y);
            break;
        default:
            break;
    }
}

void on_sample(const HandeTouchSample& s, HandeTouchLvglInput& lvgl) {
    if (!s_touch_enabled) {
        lvgl.pressed = false;
        return;
    }
    const uint32_t now = s.ms;

    if (s.pressed && s.fresh && display_is_sleeping()) {
        // The touch that wakes the panel does nothing else, for the whole press.
        display_set_sleep(false);
        s_last_touch_ms = now;
        s_waking_press = true;
        hande_touch_cancel_gesture();
        lvgl.pressed = false;
        return;
    }
    if (s_waking_press) {
        lvgl.pressed = false;
        if (s.pressed) {
            if (s.fresh) s_last_touch_ms = now;
            return;
        }
        if (!s.release_edge) return;
        s_waking_press = false;
        s_is_pressed = false;
        HandeTouchGesture dropped;
        while (hande_touch_pop_gesture(&dropped)) {}
        return;
    }

    if (s.pressed) {
        if (s.fresh) s_last_touch_ms = now;
        if (!s_is_pressed) {
            s_is_pressed = true;
            s_press_start = s.visual[0];
            s_press_start_ms = now;
            s_gesture_handled = false;
        }
        // The System Menu owns every touch while it is up (its buttons work through LVGL).
        if (hande_system_menu_active() && !s_gesture_handled) {
            s_gesture_handled = true;
            hande_touch_cancel_gesture();
        }
        if (s_gestures_enabled && !s_gesture_handled && !hande_settings_is_open() &&
            abs(s.visual[0].x - s_press_start.x) < 25 && abs(s.visual[0].y - s_press_start.y) < 25 &&
            now - s_press_start_ms >= 600) {
            s_gesture_handled = true;
            hande_touch_cancel_gesture();
            ui_status_toggle_clock();
        }
        return;
    }

    if (!s.release_edge) return;
    s_is_pressed = false;
    HandeTouchGesture g;
    while (hande_touch_pop_gesture(&g)) {
        // Splash: no deck/HUD gestures. System Menu: it owns the touch.
        if (splash_screen_is_active() || !s_gestures_enabled || hande_system_menu_active()) continue;
        route_gesture(g);
    }
}

} // namespace

void ui_touch_init(lv_display_t* disp) {
    HandeTouchConfig config;
    config.i2c_clock_hz = 400000;
    config.lock_timeout_ms = 20;
    config.report_delay_us = 200;
    config.filter.hold_on_bus_busy = 255;     // a busy bus never ends a press (8 ms reads: 3 was only 24 ms)
    config.filter.release_after_no_contact = 2;
    // A sampler task reads the panel instead of LVGL's input callback: a page slide in
    // Settings can draw for longer than a quick tap lasts, and a tap that ended before the next callback was lost
    // (bench 2026-10-29: tap right after back() lost 2 of 4; on_sample still runs on the LVGL thread).
    config.sampler_period_ms = 8;
    config.sampler_wake_on_int = true;
    config.sampler_core = ARDUINO_RUNNING_CORE;
    config.sampler_priority = 2;
    config.display = disp;
    config.on_sample = on_sample;
    config.gestures = &kGestures;
    if (!hande_touch_init(config)) Serial.println("[UI_TOUCH] Warning: touch driver did not start");

    s_last_touch_ms = millis();
    Serial.println("[UI_TOUCH] Touch driver initialized");
}

bool ui_touch_is_pressed() {
    return s_is_pressed;
}

uint32_t ui_touch_get_last_touch_ms() {
    return s_last_touch_ms;
}

void ui_touch_note_activity() {
    s_last_touch_ms = millis();
}

void ui_touch_set_enabled(bool enabled) {
    s_touch_enabled = enabled;
}

void ui_touch_set_gestures_enabled(bool enabled) {
    s_gestures_enabled = enabled;
}
