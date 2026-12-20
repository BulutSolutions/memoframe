#include "display_settings_policy.h"

#include <cassert>
#include <climits>
#include <cstddef>
#include <cstring>
#include <type_traits>

int main() {
    DisplaySettings settings = display_settings_policy::defaults();
    assert(settings.brightness == 220);
    assert(settings.accent_color_idx == 0);
    assert(settings.top_text_rgb == 0xF2F5F8);
    assert(settings.bottom_text_rgb == 0x00E599);
    assert(settings.screen_off_idle_hours == 4);
    assert(settings.hud_auto_hide == true);
    assert(!display_settings_policy::timezone_configured(settings));
    assert(display_settings_policy::accent_rgb(0) == 0x00E599);
    assert(display_settings_policy::accent_rgb(99) == 0x00E599);

    settings.timezone_offset_minutes = 300;
    assert(display_settings_policy::timezone_configured(settings));
    assert(display_settings_policy::effective_brightness(settings, true, 12,
                                                          0) == 220);
    assert(display_settings_policy::effective_brightness(settings, true, 23,
                                                          0) == 55);
    assert(display_settings_policy::effective_brightness(settings, true, 6,
                                                          0) == 55);
    assert(display_settings_policy::effective_brightness(settings, true, 7,
                                                          0) == 220);
    assert(display_settings_policy::effective_brightness(
               settings, true, 12,
               display_settings_policy::idle_screen_off_ms(
                   settings.screen_off_idle_hours)) == 0);

    settings.night_dim_enabled = false;
    assert(display_settings_policy::effective_brightness(settings, true, 23,
                                                          0) == 220);
    settings.screen_off_4h_idle = false;
    assert(display_settings_policy::effective_brightness(
               settings, true, 23,
               display_settings_policy::idle_screen_off_ms(
                   settings.screen_off_idle_hours)) == 220);

    settings.brightness = 1;
    settings.accent_color_idx = 99;
    settings.global_transition = TRANSITION_SLIDE;
    settings.night_start_hour = 99;
    settings.night_end_hour = 99;
    settings.timezone_offset_minutes = 900;
    settings.top_text_rgb = 0xFFABCDEF;
    settings.bottom_text_rgb = 0xAA123456;
    settings.screen_off_idle_hours = 99;
    settings = display_settings_policy::sanitize(settings);
    assert(settings.brightness == display_settings_policy::kMinimumBrightness);
    assert(settings.accent_color_idx == 0);
    assert(settings.global_transition == TRANSITION_SLIDE);
    assert(settings.night_start_hour == 23);
    assert(settings.night_end_hour == 7);
    assert(settings.timezone_offset_minutes == INT16_MAX);
    assert(settings.top_text_rgb == 0xABCDEF);
    assert(settings.bottom_text_rgb == 0x123456);
    assert(settings.screen_off_idle_hours == 4);
    assert(display_settings_policy::idle_screen_off_ms(1) == 1U * 60U * 60U * 1000U);
    assert(display_settings_policy::idle_screen_off_ms(8) == 8U * 60U * 60U * 1000U);

    // Verify ABI alignment and standard-layout invariants
    static_assert(sizeof(DisplaySettings) == 24, "DisplaySettings ABI size");
    static_assert(std::is_standard_layout<DisplaySettings>::value, "DisplaySettings standard layout");
    static_assert(std::is_trivially_copyable<DisplaySettings>::value, "DisplaySettings trivially copyable");
    static_assert(offsetof(DisplaySettings, brightness) == 0, "offset 0");
    static_assert(offsetof(DisplaySettings, accent_color_idx) == 1, "offset 1");
    static_assert(offsetof(DisplaySettings, global_transition) == 2, "offset 2");
    static_assert(offsetof(DisplaySettings, night_dim_enabled) == 3, "offset 3");
    static_assert(offsetof(DisplaySettings, night_start_hour) == 4, "offset 4");
    static_assert(offsetof(DisplaySettings, night_end_hour) == 5, "offset 5");
    static_assert(offsetof(DisplaySettings, screen_off_4h_idle) == 6, "offset 6");
    static_assert(offsetof(DisplaySettings, hud_auto_hide) == 7, "offset 7");
    static_assert(offsetof(DisplaySettings, timezone_offset_minutes) == 8, "offset 8");
    static_assert(offsetof(DisplaySettings, top_text_rgb) == 12, "offset 12");
    static_assert(offsetof(DisplaySettings, bottom_text_rgb) == 16, "offset 16");
    static_assert(offsetof(DisplaySettings, screen_off_idle_hours) == 20, "offset 20");
    static_assert(offsetof(DisplaySettings, sleep_timeout_s) == 22, "offset 22");

    return 0;
}
