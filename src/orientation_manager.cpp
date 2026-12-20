#include "orientation_manager.h"

#include "cycle_engine.h"
#include "hande_orientation.h"
#include "ui_touch.h"

// MemoFrame's rotation names over the shared auto-rotation (src/hande_orientation.cpp).

namespace {
bool rotation_vetoed() {
    // Never rotate under a finger or in the middle of a card transition.
    return ui_touch_is_pressed() || cycle_engine_is_transitioning();
}
}

bool orientation_init() {
    HandeOrientationConfig config;
    config.lock_timeout_ms = 10;
    config.veto = rotation_vetoed;
    return hande_orientation_init(config);
}

bool orientation_is_available() {
    return hande_orientation_available();
}

ScreenOrientation orientation_get_current() {
    return static_cast<ScreenOrientation>(hande_orientation_current());
}

uint16_t orientation_get_degrees() {
    return static_cast<uint16_t>(orientation_get_current()) * 90U;
}

void orientation_transform_touch(int16_t raw_x, int16_t raw_y,
                                 int16_t &screen_x, int16_t &screen_y) {
    orientation_policy::transform_touch(orientation_get_current(), raw_x, raw_y,
                                        screen_x, screen_y);
}

void orientation_tick() {
    hande_orientation_tick();
}
