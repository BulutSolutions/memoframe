#pragma once

#include <math.h>
#include <stdint.h>

enum ScreenOrientation : uint8_t {
    ORIENT_0 = 0,
    ORIENT_90 = 1,
    ORIENT_180 = 2,
    ORIENT_270 = 3,
};

namespace orientation_policy {

inline bool classify(float ax, float ay, ScreenOrientation &result) {
    const float abs_x = fabsf(ax);
    const float abs_y = fabsf(ay);
    if (fabsf(abs_x - abs_y) < 0.12f) return false;

    if (abs_x > abs_y && abs_x > 0.45f) {
        result = ax > 0.0f ? ORIENT_0 : ORIENT_180;
        return true;
    }
    if (abs_y > abs_x && abs_y > 0.45f) {
        result = ay < 0.0f ? ORIENT_90 : ORIENT_270;
        return true;
    }
    return false;
}

inline void transform_touch(ScreenOrientation orientation, int16_t raw_x,
                            int16_t raw_y, int16_t &screen_x,
                            int16_t &screen_y) {
    switch (orientation) {
        case ORIENT_90:
            screen_x = raw_y;
            screen_y = 479 - raw_x;
            break;
        case ORIENT_180:
            screen_x = 479 - raw_x;
            screen_y = 479 - raw_y;
            break;
        case ORIENT_270:
            screen_x = 479 - raw_y;
            screen_y = raw_x;
            break;
        default:
            screen_x = raw_x;
            screen_y = raw_y;
            break;
    }
}

}  // namespace orientation_policy
