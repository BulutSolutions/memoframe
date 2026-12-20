#pragma once

#include <stdint.h>

struct BatteryStatus {
    bool available;
    bool present;
    bool charging;
    bool external_power;
    int8_t percent;
    uint16_t voltage_mv;
};

bool battery_manager_init();
void battery_manager_tick();
BatteryStatus battery_manager_snapshot();
