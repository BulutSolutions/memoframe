#include "battery_manager.h"

#define XPOWERS_CHIP_AXP2101
#include <Arduino.h>
#include <Wire.h>
#include <XPowersLib.h>
#include "hande_pmu.h"
#include <freertos/FreeRTOS.h>
#include <freertos/portmacro.h>

#include "i2c_mutex.h"

namespace {
XPowersPMU s_power;
portMUX_TYPE s_status_mux = portMUX_INITIALIZER_UNLOCKED;
BatteryStatus s_status{false, false, false, false, -1, 0};
uint32_t s_next_poll_ms = 0;

int8_t voltage_to_percent(uint16_t mv) {
    if (mv >= 4180) return 100;
    if (mv <= 3200) return 0;
    if (mv >= 4120) return static_cast<int8_t>(92 + (mv - 4120) * 8 / 60);
    if (mv >= 4000) return static_cast<int8_t>(75 + (mv - 4000) * 17 / 120);
    if (mv >= 3900) return static_cast<int8_t>(55 + (mv - 3900) * 20 / 100);
    if (mv >= 3800) return static_cast<int8_t>(35 + (mv - 3800) * 20 / 100);
    if (mv >= 3700) return static_cast<int8_t>(20 + (mv - 3700) * 15 / 100);
    if (mv >= 3600) return static_cast<int8_t>(10 + (mv - 3600) * 10 / 100);
    if (mv >= 3400) return static_cast<int8_t>(2 + (mv - 3400) * 8 / 200);
    return static_cast<int8_t>((mv - 3200) * 2 / 200);
}

void publish(const BatteryStatus &status) {
    portENTER_CRITICAL(&s_status_mux);
    s_status = status;
    portEXIT_CRITICAL(&s_status_mux);
}
}

bool battery_manager_init() {
    if (!i2c_mutex_lock(100)) return false;
    const bool ready = s_power.begin(Wire, AXP2101_SLAVE_ADDRESS, 15, 14);
    if (ready) {
        hande_pmu_apply_common(s_power);
    }
    i2c_mutex_unlock();

    BatteryStatus initial{ready, false, false, false, -1, 0};
    publish(initial);
    Serial.println(ready ? "[BATTERY] AXP2101 initialized"
                         : "[BATTERY] AXP2101 unavailable");
    if (ready) battery_manager_tick();
    return ready;
}

void battery_manager_tick() {
    const uint32_t now = millis();
    if (static_cast<int32_t>(now - s_next_poll_ms) < 0) return;
    s_next_poll_ms = now + 10000;

    BatteryStatus status = battery_manager_snapshot();
    if (!status.available || !i2c_mutex_lock(20)) return;
    status.present = s_power.isBatteryConnect();
    status.charging = s_power.isCharging();
    status.external_power = s_power.isVbusIn();
    status.voltage_mv = status.present ? s_power.getBattVoltage() : 0;
    status.percent = status.present ? voltage_to_percent(status.voltage_mv) : -1;
    if (status.external_power && !status.charging && status.voltage_mv >= 4120) {
        status.percent = 100;
    }
    i2c_mutex_unlock();
    publish(status);
}

BatteryStatus battery_manager_snapshot() {
    BatteryStatus result{};
    portENTER_CRITICAL(&s_status_mux);
    result = s_status;
    portEXIT_CRITICAL(&s_status_mux);
    return result;
}
