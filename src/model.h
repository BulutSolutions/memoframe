#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

constexpr size_t MAX_ITEMS = 500;
constexpr size_t MAX_SECTIONS = 16;
constexpr size_t ITEM_TEXT_MAX = 256;    // 120 chars UTF-8 safe
constexpr size_t ITEM_ID_MAX = 16;
constexpr size_t SECTION_ID_MAX = 16;
constexpr size_t SECTION_NAME_MAX = 32;

enum OrderMode : uint8_t {
    ORDER_SEQUENTIAL = 0,
    ORDER_SHUFFLE = 1
};

enum RevealMode : uint8_t {
    REVEAL_ALWAYS = 0,
    REVEAL_TAP = 1
};

enum TransitionType : uint8_t {
    TRANSITION_CROSSFADE = 0,
    TRANSITION_SLIDE = 1,
    TRANSITION_NONE = 2
};

enum DwellMode : uint8_t {
    DWELL_AUTO = 0,
    DWELL_FIXED = 1
};

enum StudyMode : uint8_t {
    STUDY_ALL = 0,
    STUDY_STARRED_ONLY = 1,
    STUDY_WEIGHTED_SRS = 2
};

struct Item {
    char id[ITEM_ID_MAX];
    char top[ITEM_TEXT_MAX];
    char bottom[ITEM_TEXT_MAX];
    bool enabled;
    bool starred;
    uint8_t difficulty; // 0 = Normal, 1 = Hard (3x frequency), 2 = Mastered (0.3x frequency)
    uint16_t order;
};

struct Section {
    char id[SECTION_ID_MAX];
    char name[SECTION_NAME_MAX];
    OrderMode order;
    RevealMode reveal;
    TransitionType transition;
    DwellMode dwell_mode;
    uint16_t fixed_dwell_s; // used if dwell_mode == DWELL_FIXED
    StudyMode study_mode;
    uint16_t item_count;
    Item items[MAX_ITEMS];
};

struct Library {
    uint32_t schema;
    uint8_t section_count;
    uint8_t active_section_idx;
    Section sections[MAX_SECTIONS];
};

struct DisplaySettings {
    uint8_t brightness;             // 20..255 (default 220)
    uint8_t accent_color_idx;       // legacy palette index; retained for migration
    TransitionType global_transition;// default crossfade
    bool night_dim_enabled;         // default true
    uint8_t night_start_hour;       // default 23
    uint8_t night_end_hour;         // default 7
    bool screen_off_4h_idle;        // default true
    bool hud_auto_hide;             // default true: auto-hides HUD after inactivity
    // JavaScript Date.getTimezoneOffset(); INT16_MAX means not configured.
    int16_t timezone_offset_minutes;
    uint32_t top_text_rgb;          // natural 0xRRGGBB
    uint32_t bottom_text_rgb;       // natural 0xRRGGBB; also the UI accent
    uint8_t screen_off_idle_hours;  // 1..8 hours (default 4)
    uint16_t sleep_timeout_s;       // 0 = Never; 15, 30, 60, or 300 seconds
};

struct DisplaySnapshot {
    char top[ITEM_TEXT_MAX];
    char bottom[ITEM_TEXT_MAX];
    bool has_bottom;
    bool bottom_revealed;
    uint32_t dwell_ms;
    TransitionType transition;
};
