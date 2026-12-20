#pragma once

#include <stdint.h>
#include "orientation_policy.h"

bool orientation_init();
bool orientation_is_available();
void orientation_tick();
ScreenOrientation orientation_get_current();
uint16_t orientation_get_degrees();
void orientation_transform_touch(int16_t raw_x, int16_t raw_y,
                                 int16_t &screen_x, int16_t &screen_y);
