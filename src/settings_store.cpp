#include "settings_store.h"

#include "display_settings_policy.h"

#include <Preferences.h>
#include <freertos/FreeRTOS.h>
#include <freertos/portmacro.h>

#include <cstring>
#include <cstddef>
#include <type_traits>

namespace {

constexpr char kNamespace[] = "mf_display";
constexpr char kRecordKey[] = "record";
constexpr uint32_t kMagic = 0x4D465354U;  // MFST
constexpr uint16_t kSchema = 5;

struct LegacyDisplaySettingsV1 {
    uint8_t brightness;
    uint8_t accent_color_idx;
    TransitionType global_transition;
    bool night_dim_enabled;
    uint8_t night_start_hour;
    uint8_t night_end_hour;
    bool screen_off_4h_idle;
    int16_t timezone_offset_minutes;
};

struct LegacyPersistedRecordV1 {
    uint32_t magic;
    uint16_t schema;
    uint16_t reserved;
    LegacyDisplaySettingsV1 settings;
    uint32_t crc32;
};

// Schema 2 layout, retained exactly so existing devices migrate safely.
struct PersistedDisplaySettingsV2 {
    uint8_t brightness;
    uint8_t accent_color_idx;
    TransitionType global_transition;
    bool night_dim_enabled;
    uint8_t night_start_hour;
    uint8_t night_end_hour;
    bool screen_off_4h_idle;
    int16_t timezone_offset_minutes;
    uint32_t top_text_rgb;
    uint32_t bottom_text_rgb;
};

struct PersistedRecordV2 {
    uint32_t magic;
    uint16_t schema;
    uint16_t reserved;
    PersistedDisplaySettingsV2 settings;
    uint32_t crc32;
};

// Schema 3 layout, retained exactly so existing devices migrate safely.
struct PersistedDisplaySettingsV3 {
    uint8_t brightness;
    uint8_t accent_color_idx;
    TransitionType global_transition;
    bool night_dim_enabled;
    uint8_t night_start_hour;
    uint8_t night_end_hour;
    bool screen_off_4h_idle;
    int16_t timezone_offset_minutes;
    uint32_t top_text_rgb;
    uint32_t bottom_text_rgb;
    uint8_t screen_off_idle_hours;
};

struct PersistedRecordV3 {
    uint32_t magic;
    uint16_t schema;
    uint16_t reserved;
    PersistedDisplaySettingsV3 settings;
    uint32_t crc32;
};

// Schema 4 layout, retained exactly so existing devices migrate safely.
struct PersistedDisplaySettingsV4 {
    uint8_t brightness;
    uint8_t accent_color_idx;
    TransitionType global_transition;
    bool night_dim_enabled;
    uint8_t night_start_hour;
    uint8_t night_end_hour;
    bool screen_off_4h_idle;
    int16_t timezone_offset_minutes;
    uint32_t top_text_rgb;
    uint32_t bottom_text_rgb;
    uint8_t screen_off_idle_hours;
    uint16_t sleep_timeout_s;
};

struct PersistedRecordV4 {
    uint32_t magic;
    uint16_t schema;
    uint16_t reserved;
    PersistedDisplaySettingsV4 settings;
    uint32_t crc32;
};

struct PersistedRecord {
    uint32_t magic;
    uint16_t schema;
    uint16_t reserved;
    DisplaySettings settings;
    uint32_t crc32;
};

static_assert(std::is_trivially_copyable<DisplaySettings>::value,
              "DisplaySettings must remain trivially copyable POD");
static_assert(std::is_standard_layout<DisplaySettings>::value,
              "DisplaySettings must remain standard layout");
static_assert(std::is_trivially_copyable<PersistedRecord>::value,
              "Persisted settings record must remain trivially copyable POD");
static_assert(std::is_standard_layout<PersistedRecord>::value,
              "Persisted settings record must remain standard layout");

static_assert(offsetof(DisplaySettings, brightness) == 0, "brightness offset");
static_assert(offsetof(DisplaySettings, accent_color_idx) == 1, "accent offset");
static_assert(offsetof(DisplaySettings, global_transition) == 2, "transition offset");
static_assert(offsetof(DisplaySettings, night_dim_enabled) == 3, "night_dim offset");
static_assert(offsetof(DisplaySettings, night_start_hour) == 4, "night_start offset");
static_assert(offsetof(DisplaySettings, night_end_hour) == 5, "night_end offset");
static_assert(offsetof(DisplaySettings, screen_off_4h_idle) == 6, "screen_off offset");
static_assert(offsetof(DisplaySettings, hud_auto_hide) == 7, "hud_auto_hide offset");
static_assert(offsetof(DisplaySettings, timezone_offset_minutes) == 8, "timezone offset");
static_assert(offsetof(DisplaySettings, top_text_rgb) == 12, "top_color offset");
static_assert(offsetof(DisplaySettings, bottom_text_rgb) == 16, "bottom_color offset");
static_assert(offsetof(DisplaySettings, screen_off_idle_hours) == 20, "idle_hours offset");
static_assert(offsetof(DisplaySettings, sleep_timeout_s) == 22, "sleep_timeout offset");

static_assert(sizeof(LegacyDisplaySettingsV1) == 10,
              "schema-1 settings layout changed; migration would be unsafe");
static_assert(sizeof(LegacyPersistedRecordV1) == 24,
              "schema-1 record layout changed; migration would be unsafe");
static_assert(sizeof(PersistedDisplaySettingsV2) == 20,
              "schema-2 settings layout changed; migration would be unsafe");
static_assert(sizeof(PersistedRecordV2) == 32,
              "schema-2 record layout changed; migration would be unsafe");
static_assert(sizeof(PersistedDisplaySettingsV3) == 24,
              "schema-3 settings layout changed; migration would be unsafe");
static_assert(sizeof(PersistedRecordV3) == 36,
              "schema-3 record layout changed; migration would be unsafe");
static_assert(sizeof(PersistedDisplaySettingsV4) == 24,
              "schema-4 settings layout changed; migration would be unsafe");
static_assert(sizeof(PersistedRecordV4) == 36,
              "schema-4 record layout changed; migration would be unsafe");
static_assert(sizeof(DisplaySettings) == 24,
              "schema-5 settings layout changed; migration would be unsafe");
static_assert(sizeof(PersistedRecord) == 36,
              "schema-5 record layout changed; migration would be unsafe");

portMUX_TYPE s_settings_mux = portMUX_INITIALIZER_UNLOCKED;
DisplaySettings s_settings = display_settings_policy::defaults();
uint32_t s_generation = 1;

uint32_t crc32_bytes(const uint8_t* data, size_t length) {
    uint32_t crc = 0xFFFFFFFFU;
    for (size_t index = 0; index < length; ++index) {
        crc ^= data[index];
        for (uint8_t bit = 0; bit < 8; ++bit) {
            const uint32_t mask = 0U - (crc & 1U);
            crc = (crc >> 1U) ^ (0xEDB88320U & mask);
        }
    }
    return ~crc;
}

uint32_t record_crc(const PersistedRecord& record) {
    return crc32_bytes(reinterpret_cast<const uint8_t*>(&record),
                       offsetof(PersistedRecord, crc32));
}

PersistedRecord make_record(const DisplaySettings& settings) {
    const DisplaySettings clean = display_settings_policy::sanitize(settings);
    PersistedRecord record{};
    record.magic = kMagic;
    record.schema = kSchema;
    record.settings.brightness = clean.brightness;
    record.settings.accent_color_idx = clean.accent_color_idx;
    record.settings.global_transition = clean.global_transition;
    record.settings.night_dim_enabled = clean.night_dim_enabled;
    record.settings.night_start_hour = clean.night_start_hour;
    record.settings.night_end_hour = clean.night_end_hour;
    record.settings.screen_off_4h_idle = clean.screen_off_4h_idle;
    record.settings.hud_auto_hide = clean.hud_auto_hide;
    record.settings.timezone_offset_minutes = clean.timezone_offset_minutes;
    record.settings.top_text_rgb = clean.top_text_rgb;
    record.settings.bottom_text_rgb = clean.bottom_text_rgb;
    record.settings.screen_off_idle_hours = clean.screen_off_idle_hours;
    record.settings.sleep_timeout_s = clean.sleep_timeout_s;
    record.crc32 = record_crc(record);
    return record;
}

bool settings_equal(const DisplaySettings& left,
                    const DisplaySettings& right) {
    return left.brightness == right.brightness &&
           left.accent_color_idx == right.accent_color_idx &&
           left.global_transition == right.global_transition &&
           left.night_dim_enabled == right.night_dim_enabled &&
           left.night_start_hour == right.night_start_hour &&
           left.night_end_hour == right.night_end_hour &&
           left.screen_off_4h_idle == right.screen_off_4h_idle &&
           left.hud_auto_hide == right.hud_auto_hide &&
           left.timezone_offset_minutes == right.timezone_offset_minutes &&
           left.top_text_rgb == right.top_text_rgb &&
           left.bottom_text_rgb == right.bottom_text_rgb &&
           left.screen_off_idle_hours == right.screen_off_idle_hours &&
           left.sleep_timeout_s == right.sleep_timeout_s;
}

bool record_valid(const PersistedRecord& record) {
    return record.magic == kMagic && record.schema == kSchema &&
           record.crc32 == record_crc(record);
}

bool legacy_record_valid(const LegacyPersistedRecordV1& record) {
    return record.magic == kMagic && record.schema == 1 &&
           record.crc32 == crc32_bytes(
               reinterpret_cast<const uint8_t*>(&record),
               offsetof(LegacyPersistedRecordV1, crc32));
}

bool record_v2_valid(const PersistedRecordV2& record) {
    return record.magic == kMagic && record.schema == 2 &&
           record.crc32 == crc32_bytes(
               reinterpret_cast<const uint8_t*>(&record),
               offsetof(PersistedRecordV2, crc32));
}

bool record_v3_valid(const PersistedRecordV3& record) {
    return record.magic == kMagic && record.schema == 3 &&
           record.crc32 == crc32_bytes(
               reinterpret_cast<const uint8_t*>(&record),
               offsetof(PersistedRecordV3, crc32));
}

bool record_v4_valid(const PersistedRecordV4& record) {
    return record.magic == kMagic && record.schema == 4 &&
           record.crc32 == crc32_bytes(
               reinterpret_cast<const uint8_t*>(&record),
               offsetof(PersistedRecordV4, crc32));
}

void publish(const DisplaySettings& settings) {
    portENTER_CRITICAL(&s_settings_mux);
    s_settings = settings;
    ++s_generation;
    if (s_generation == 0) s_generation = 1;
    portEXIT_CRITICAL(&s_settings_mux);
}

}  // namespace

bool settings_store_init() {
    DisplaySettings loaded = display_settings_policy::defaults();
    bool valid = false;
    Preferences preferences;
    if (preferences.begin(kNamespace, true)) {
        PersistedRecord record{};
        const size_t stored_length = preferences.getBytesLength(kRecordKey);
        if (stored_length == sizeof(record)) {
            if (preferences.getBytes(kRecordKey, &record, sizeof(record)) ==
                    sizeof(record) && record_valid(record)) {
                loaded = display_settings_policy::sanitize(record.settings);
                valid = true;
            } else {
                PersistedRecordV4 old_v4{};
                if (preferences.getBytes(kRecordKey, &old_v4, sizeof(old_v4)) ==
                        sizeof(old_v4) && record_v4_valid(old_v4)) {
                    loaded.brightness = old_v4.settings.brightness;
                    loaded.accent_color_idx = old_v4.settings.accent_color_idx;
                    loaded.global_transition = old_v4.settings.global_transition;
                    loaded.night_dim_enabled = old_v4.settings.night_dim_enabled;
                    loaded.night_start_hour = old_v4.settings.night_start_hour;
                    loaded.night_end_hour = old_v4.settings.night_end_hour;
                    loaded.screen_off_4h_idle = old_v4.settings.screen_off_4h_idle;
                    loaded.hud_auto_hide = true;
                    loaded.timezone_offset_minutes = old_v4.settings.timezone_offset_minutes;
                    loaded.top_text_rgb = old_v4.settings.top_text_rgb;
                    loaded.bottom_text_rgb = old_v4.settings.bottom_text_rgb;
                    loaded.screen_off_idle_hours = old_v4.settings.screen_off_idle_hours;
                    loaded.sleep_timeout_s = old_v4.settings.sleep_timeout_s;
                    loaded = display_settings_policy::sanitize(loaded);
                    valid = true;
                } else {
                    PersistedRecordV3 old_v3{};
                    if (preferences.getBytes(kRecordKey, &old_v3, sizeof(old_v3)) ==
                            sizeof(old_v3) && record_v3_valid(old_v3)) {
                        loaded.brightness = old_v3.settings.brightness;
                        loaded.accent_color_idx = old_v3.settings.accent_color_idx;
                        loaded.global_transition = old_v3.settings.global_transition;
                        loaded.night_dim_enabled = old_v3.settings.night_dim_enabled;
                        loaded.night_start_hour = old_v3.settings.night_start_hour;
                        loaded.night_end_hour = old_v3.settings.night_end_hour;
                        loaded.screen_off_4h_idle = old_v3.settings.screen_off_4h_idle;
                        loaded.hud_auto_hide = true;
                        loaded.timezone_offset_minutes = old_v3.settings.timezone_offset_minutes;
                        loaded.top_text_rgb = old_v3.settings.top_text_rgb;
                        loaded.bottom_text_rgb = old_v3.settings.bottom_text_rgb;
                        loaded.screen_off_idle_hours = old_v3.settings.screen_off_idle_hours;
                        loaded.sleep_timeout_s = display_settings_policy::kDefaultSleepTimeoutS;
                        loaded = display_settings_policy::sanitize(loaded);
                        valid = true;
                    }
                }
            }
        } else if (stored_length == sizeof(PersistedRecordV2)) {
            PersistedRecordV2 old_record{};
            if (preferences.getBytes(kRecordKey, &old_record, sizeof(old_record)) ==
                    sizeof(old_record) && record_v2_valid(old_record)) {
                loaded.brightness = old_record.settings.brightness;
                loaded.accent_color_idx = old_record.settings.accent_color_idx;
                loaded.global_transition = old_record.settings.global_transition;
                loaded.night_dim_enabled = old_record.settings.night_dim_enabled;
                loaded.night_start_hour = old_record.settings.night_start_hour;
                loaded.night_end_hour = old_record.settings.night_end_hour;
                loaded.screen_off_4h_idle = old_record.settings.screen_off_4h_idle;
                loaded.timezone_offset_minutes = old_record.settings.timezone_offset_minutes;
                loaded.top_text_rgb = old_record.settings.top_text_rgb;
                loaded.bottom_text_rgb = old_record.settings.bottom_text_rgb;
                loaded.screen_off_idle_hours = display_settings_policy::kDefaultIdleScreenOffHours;
                loaded = display_settings_policy::sanitize(loaded);
                valid = true;
            }
        } else if (stored_length == sizeof(LegacyPersistedRecordV1)) {
            LegacyPersistedRecordV1 legacy{};
            if (preferences.getBytes(kRecordKey, &legacy, sizeof(legacy)) ==
                    sizeof(legacy) && legacy_record_valid(legacy)) {
                loaded.brightness = legacy.settings.brightness;
                loaded.accent_color_idx = legacy.settings.accent_color_idx;
                loaded.global_transition = legacy.settings.global_transition;
                loaded.night_dim_enabled = legacy.settings.night_dim_enabled;
                loaded.night_start_hour = legacy.settings.night_start_hour;
                loaded.night_end_hour = legacy.settings.night_end_hour;
                loaded.screen_off_4h_idle =
                    legacy.settings.screen_off_4h_idle;
                loaded.timezone_offset_minutes =
                    legacy.settings.timezone_offset_minutes;
                loaded.bottom_text_rgb = display_settings_policy::accent_rgb(
                    legacy.settings.accent_color_idx);
                loaded = display_settings_policy::sanitize(loaded);
                valid = true;
            }
        }
        preferences.end();
    }
    publish(loaded);
    return valid;
}

DisplaySettings settings_store_snapshot(uint32_t* generation) {
    DisplaySettings snapshot{};
    portENTER_CRITICAL(&s_settings_mux);
    snapshot = s_settings;
    if (generation) *generation = s_generation;
    portEXIT_CRITICAL(&s_settings_mux);
    return snapshot;
}

bool settings_store_update(const DisplaySettings& settings) {
    const PersistedRecord record = make_record(settings);
    if (settings_equal(settings_store_snapshot(), record.settings)) return true;
    PersistedRecord verify{};
    Preferences preferences;
    if (!preferences.begin(kNamespace, false)) return false;
    const bool written =
        preferences.putBytes(kRecordKey, &record, sizeof(record)) ==
            sizeof(record) &&
        preferences.getBytes(kRecordKey, &verify, sizeof(verify)) ==
            sizeof(verify) &&
        std::memcmp(&record, &verify, sizeof(record)) == 0 &&
        record_valid(verify);
    preferences.end();
    if (!written) return false;
    publish(record.settings);
    return true;
}
