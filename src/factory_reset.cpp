#include "factory_reset.h"

#include <Arduino.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <atomic>
#include <esp_system.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "littlefs_mutex.h"
#include "web_server.h"
#include "wifi_manager.h"

namespace {
std::atomic<bool> s_active{false};

bool erase_app_data() {
    Serial.println("[FACTORY_RESET] Clearing MemoFrame data only");
    bool ok = true;
    {
        LittleFSLock lock;
        LittleFS.begin(false);
        ok = LittleFS.remove("/mf_local/library.json.part") ||
             !LittleFS.exists("/mf_local/library.json.part");
        ok = (LittleFS.remove("/mf_local/library.json.bak") ||
              !LittleFS.exists("/mf_local/library.json.bak")) && ok;
        ok = (LittleFS.remove("/mf_local/library.json") ||
              !LittleFS.exists("/mf_local/library.json")) && ok;
    }
    Preferences preferences;
    for (const char* ns : {"mf_networks", "mf_time", "mf_rotate", "mf_display"}) {
        if (!preferences.begin(ns, false)) {
            ok = false;
            continue;
        }
        ok = preferences.clear() && ok;
        preferences.end();
    }
    Serial.println(ok ? "[RESET] Complete" : "[RESET] Incomplete");
    return ok;
}

std::atomic<bool> s_request{false};
}  // namespace

bool memoframe_factory_reset() {
    bool expected = false;
    if (!s_active.compare_exchange_strong(expected, true)) return false;
    wifi_web_close();
    web_server_stop();  // finish any active request before erasing settings and cards
    const bool ok = erase_app_data();
    // On success the menu leaves the app, so the flag stays set until then.
    if (!ok) s_active.store(false);
    return ok;
}

bool factory_reset_begin() {
    if (s_active.load()) return false;
    return !s_request.exchange(true);
}

bool take_reset_request() { return s_request.exchange(false); }

bool factory_reset_is_active() {
    return s_active.load();
}
