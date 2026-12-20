#pragma once

#include "model.h"

#include <stdint.h>
#include <limits.h>

namespace display_settings_policy {

constexpr uint8_t kMinimumBrightness = 20;
constexpr uint8_t kDefaultBrightness = 220;
constexpr uint8_t kMinimumIdleScreenOffHours = 1;
constexpr uint8_t kMaximumIdleScreenOffHours = 8;
constexpr uint8_t kDefaultIdleScreenOffHours = 4;
constexpr uint16_t kDefaultSleepTimeoutS = 0;

inline uint32_t idle_screen_off_ms(uint8_t hours) {
    const uint8_t clamped = hours < kMinimumIdleScreenOffHours
        ? kMinimumIdleScreenOffHours
        : (hours > kMaximumIdleScreenOffHours
            ? kMaximumIdleScreenOffHours : hours);
    return static_cast<uint32_t>(clamped) * 60U * 60U * 1000U;
}

inline DisplaySettings defaults() {
    return {
        kDefaultBrightness,
        0,
        TRANSITION_CROSSFADE,
        true,
        23,
        7,
        true,
        true,
        INT16_MAX,
        0xF2F5F8,  // Anti-halation primary off-white
        0x00E599,  // High luminous-efficacy Emerald
        kDefaultIdleScreenOffHours,
        kDefaultSleepTimeoutS,
    };
}

inline bool transition_valid(TransitionType transition) {
    return transition == TRANSITION_CROSSFADE ||
           transition == TRANSITION_SLIDE || transition == TRANSITION_NONE;
}

inline bool sleep_timeout_valid(uint16_t timeout_s) {
    return timeout_s == 0 || timeout_s == 15 || timeout_s == 30 ||
           timeout_s == 60 || timeout_s == 300;
}

inline DisplaySettings sanitize(DisplaySettings value) {
    if (value.brightness < kMinimumBrightness) {
        value.brightness = kMinimumBrightness;
    }
    if (value.accent_color_idx > 4) value.accent_color_idx = 0;
    value.top_text_rgb &= 0xFFFFFFU;
    value.bottom_text_rgb &= 0xFFFFFFU;
    if (value.screen_off_idle_hours < kMinimumIdleScreenOffHours ||
        value.screen_off_idle_hours > kMaximumIdleScreenOffHours) {
        value.screen_off_idle_hours = kDefaultIdleScreenOffHours;
    }
    if (!sleep_timeout_valid(value.sleep_timeout_s)) {
        value.sleep_timeout_s = kDefaultSleepTimeoutS;
    }
    if (!transition_valid(value.global_transition)) {
        value.global_transition = TRANSITION_CROSSFADE;
    }
    if (value.night_start_hour > 23) value.night_start_hour = 23;
    if (value.night_end_hour > 23) value.night_end_hour = 7;
    if (value.timezone_offset_minutes != INT16_MAX &&
        (value.timezone_offset_minutes < -840 ||
         value.timezone_offset_minutes > 840)) {
        value.timezone_offset_minutes = INT16_MAX;
    }
    return value;
}

inline bool timezone_configured(const DisplaySettings& settings) {
    return settings.timezone_offset_minutes >= -840 &&
           settings.timezone_offset_minutes <= 840;
}

inline uint32_t accent_rgb(uint8_t index) {
    constexpr uint32_t kAccents[] = {
        0x00E599,  // emerald (high lm/W active accent)
        0x00C8FF,  // cyan (high visibility)
        0xFFB300,  // amber (warm caution)
        0xA855F7,  // violet (accent mode)
        0xFF3B56,  // coral (alert/emphasis)
    };
    return kAccents[index <= 4 ? index : 0];
}

inline bool hour_in_window(uint8_t hour, uint8_t start, uint8_t end) {
    if (start == end) return true;
    return start < end ? (hour >= start && hour < end)
                       : (hour >= start || hour < end);
}

inline uint8_t effective_brightness(const DisplaySettings& settings,
                                    bool time_valid, uint8_t local_hour,
                                    uint32_t idle_ms) {
    if (settings.screen_off_4h_idle &&
        idle_ms >= idle_screen_off_ms(settings.screen_off_idle_hours)) return 0;
    if (settings.night_dim_enabled && time_valid &&
        hour_in_window(local_hour, settings.night_start_hour,
                       settings.night_end_hour)) {
        const uint8_t quarter = static_cast<uint8_t>(settings.brightness / 4U);
        return quarter < 8 ? 8 : quarter;
    }
    return settings.brightness;
}

}  // namespace display_settings_policy
