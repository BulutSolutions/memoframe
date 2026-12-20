#include "card_json.h"
#include "library_store.h"
#include "library_export.h"
#include "json_store.h"
#include "littlefs_mutex.h"
#include <LittleFS.h>
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <esp_partition.h>
#include <string.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

static constexpr const char* LIBRARY_PATH = "/mf_local/library.json";
static constexpr size_t MAX_STORAGE_BYTES = 512 * 1024; // 512 KB library budget

static Library* s_library = nullptr;
static SemaphoreHandle_t s_model_mutex = nullptr;
static bool s_initialized = false;
static bool s_persist_blocked = false;

static bool persist_or_restore();

static void generate_id(char* out, size_t len) {
    static const char charset[] = "0123456789abcdefghijklmnopqrstuvwxyz";
    for (size_t i = 0; i < len - 1; ++i) {
        out[i] = charset[esp_random() % (sizeof(charset) - 1)];
    }
    out[len - 1] = '\0';
}

static void ensure_allocated() {
    if (!s_library) {
        s_library = static_cast<Library*>(heap_caps_malloc(sizeof(Library), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
        if (!s_library) {
            s_library = static_cast<Library*>(malloc(sizeof(Library)));
        }
        if (s_library) {
            memset(s_library, 0, sizeof(Library));
        }
    }
}

static void populate_defaults() {
    ensure_allocated();
    if (!s_library) return;

    memset(s_library, 0, sizeof(Library));
    s_library->schema = 1;
    s_library->section_count = 1;
    s_library->active_section_idx = 0;

    Section& sec = s_library->sections[0];
    snprintf(sec.id, sizeof(sec.id), "start");
    snprintf(sec.name, sizeof(sec.name), "Getting started");
    sec.order = ORDER_SEQUENTIAL;
    sec.reveal = REVEAL_ALWAYS;
    sec.transition = TRANSITION_CROSSFADE;
    sec.dwell_mode = DWELL_AUTO;
    sec.fixed_dwell_s = 10;

    struct SampleCard {
        const char* top;
        const char* bottom;
    };

    // First-run deck: shown on a new board and after a factory reset. It
    // teaches the gestures and how to add cards; users delete it once they
    // have their own decks. Card text is one line of 52 px Noto Sans in a
    // 368 px marquee (cycle_engine.cpp): every side here fits without scrolling.
    static const SampleCard kSamples[] = {
        {"Hello!", "MemoFrame"},
        {"Next card", "Swipe left"},
        {"Go back", "Swipe right"},
        {"Menu", "Swipe down"},
        {"Next deck", "Swipe up"},
        {"Add cards", "Web Manager"},
        {"Paste a list", "dog - perro"},
        {"Show it more", "Mark it Hard"},
        {"System menu", "Hold BOOT 5 s"},
        {"Ready?", "Make a deck"},
    };

    sec.item_count = sizeof(kSamples) / sizeof(kSamples[0]);
    for (size_t i = 0; i < sec.item_count; ++i) {
        generate_id(sec.items[i].id, sizeof(sec.items[i].id));
        snprintf(sec.items[i].top, sizeof(sec.items[i].top), "%s", kSamples[i].top);
        snprintf(sec.items[i].bottom, sizeof(sec.items[i].bottom), "%s", kSamples[i].bottom);
        sec.items[i].enabled = true;
        sec.items[i].order = i;
    }
}

static bool deserialize_library(const JsonDocument& doc) {
    if (!doc["schema"].is<int>()) {
        return false;
    }

    ensure_allocated();
    if (!s_library) return false;

    memset(s_library, 0, sizeof(Library));
    s_library->schema = doc["schema"] | 1;
    
    JsonArrayConst sections_arr = doc["sections"].as<JsonArrayConst>();
    s_library->section_count = 0;
    
    for (JsonObjectConst sec_obj : sections_arr) {
        if (s_library->section_count >= MAX_SECTIONS) break;
        Section& sec = s_library->sections[s_library->section_count];
        
        const char* sec_id = sec_obj["id"] | "sec";
        const char* sec_name = sec_obj["name"] | "Default";
        snprintf(sec.id, sizeof(sec.id), "%s", sec_id);
        snprintf(sec.name, sizeof(sec.name), "%s", sec_name);
        
        const char* order_str = sec_obj["order"] | "sequential";
        sec.order = (strcmp(order_str, "shuffle") == 0) ? ORDER_SHUFFLE : ORDER_SEQUENTIAL;
        
        const char* reveal_str = sec_obj["reveal"] | "always";
        sec.reveal = (strcmp(reveal_str, "tap") == 0) ? REVEAL_TAP : REVEAL_ALWAYS;
        
        const char* trans_str = sec_obj["transition"] | "crossfade";
        if (strcmp(trans_str, "slide") == 0) sec.transition = TRANSITION_SLIDE;
        else if (strcmp(trans_str, "none") == 0) sec.transition = TRANSITION_NONE;
        else sec.transition = TRANSITION_CROSSFADE;
        
        const char* dwell_str = sec_obj["dwell"] | "auto";
        sec.dwell_mode = (strcmp(dwell_str, "auto") == 0) ? DWELL_AUTO : DWELL_FIXED;
        sec.fixed_dwell_s = sec_obj["dwell_s"] | 10;

        const char* study_str = sec_obj["study_mode"] | "all";
        if (strcmp(study_str, "starred") == 0) sec.study_mode = STUDY_STARRED_ONLY;
        else if (strcmp(study_str, "weighted") == 0) sec.study_mode = STUDY_WEIGHTED_SRS;
        else sec.study_mode = STUDY_ALL;
        
        JsonArrayConst items_arr = sec_obj["items"].as<JsonArrayConst>();
        sec.item_count = 0;
        for (JsonObjectConst item_obj : items_arr) {
            if (sec.item_count >= MAX_ITEMS) break;
            Item& item = sec.items[sec.item_count];
            
            const char* id = item_obj["id"] | "";
            if (strlen(id) == 0) {
                generate_id(item.id, sizeof(item.id));
            } else {
                snprintf(item.id, sizeof(item.id), "%s", id);
            }
            
            const char* top = item_obj["top"] | "";
            const char* bottom = item_obj["bottom"] | "";
            snprintf(item.top, sizeof(item.top), "%s", top);
            snprintf(item.bottom, sizeof(item.bottom), "%s", bottom);
            item.enabled = item_obj["enabled"] | true;
            item.starred = item_obj["starred"] | false;
            item.difficulty = item_obj["difficulty"] | 0;
            item.order = item_obj["order"] | sec.item_count;
            sec.item_count++;
        }
        
        s_library->section_count++;
    }
    
    if (s_library->section_count == 0) {
        populate_defaults();
    }
    s_library->active_section_idx = 0;
    return true;
}

static bool library_document_valid(const JsonDocument& doc) {
    if (!doc["schema"].is<int>() || !doc["sections"].is<JsonArrayConst>()) {
        return false;
    }
    const JsonArrayConst sections = doc["sections"].as<JsonArrayConst>();
    if (sections.size() == 0 || sections.size() > MAX_SECTIONS) return false;
    for (JsonObjectConst section : sections) {
        if (!section["id"].is<const char*>() ||
            !section["name"].is<const char*>() ||
            !section["items"].is<JsonArrayConst>() ||
            section["items"].as<JsonArrayConst>().size() > MAX_ITEMS) {
            return false;
        }
        for (JsonObjectConst item : section["items"].as<JsonArrayConst>()) {
            if (!item["top"].is<const char*>() ||
                !item["bottom"].is<const char*>()) {
                return false;
            }
        }
    }
    return true;
}

static void serialize_library(JsonDocument& doc) {
    if (!s_library) return;
    doc["schema"] = s_library->schema;
    JsonArray sections_arr = doc["sections"].to<JsonArray>();
    
    for (size_t s = 0; s < s_library->section_count; ++s) {
        const Section& sec = s_library->sections[s];
        JsonObject sec_obj = sections_arr.add<JsonObject>();
        sec_obj["id"] = sec.id;
        sec_obj["name"] = sec.name;
        sec_obj["order"] = (sec.order == ORDER_SHUFFLE) ? "shuffle" : "sequential";
        sec_obj["reveal"] = (sec.reveal == REVEAL_TAP) ? "tap" : "always";
        sec_obj["transition"] = (sec.transition == TRANSITION_SLIDE) ? "slide" : (sec.transition == TRANSITION_NONE ? "none" : "crossfade");
        sec_obj["dwell"] = (sec.dwell_mode == DWELL_AUTO) ? "auto" : "fixed";
        if (sec.dwell_mode == DWELL_FIXED) {
            sec_obj["dwell_s"] = sec.fixed_dwell_s;
        }
        sec_obj["study_mode"] = (sec.study_mode == STUDY_STARRED_ONLY) ? "starred" : ((sec.study_mode == STUDY_WEIGHTED_SRS) ? "weighted" : "all");
        
        JsonArray items_arr = sec_obj["items"].to<JsonArray>();
        for (size_t i = 0; i < sec.item_count; ++i) {
            const Item& item = sec.items[i];
            JsonObject item_obj = items_arr.add<JsonObject>();
            item_obj["id"] = item.id;
            item_obj["top"] = item.top;
            item_obj["bottom"] = item.bottom;
            item_obj["enabled"] = item.enabled;
            item_obj["starred"] = item.starred;
            item_obj["difficulty"] = item.difficulty;
            item_obj["order"] = item.order;
        }
    }
}

// Refuse to format an unrecognized or damaged filesystem. Only initialize blank flash.
static bool library_partition_blank() {
    const esp_partition_t* part =
        esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "spiffs");
    if (!part) return false;
    uint8_t buf[512];
    for (size_t off = 0; off < part->size; off += sizeof(buf)) {
        const size_t n = part->size - off < sizeof(buf) ? part->size - off : sizeof(buf);
        if (esp_partition_read(part, off, buf, n) != ESP_OK) return false;
        for (size_t i = 0; i < n; ++i) if (buf[i] != 0xff) return false;
    }
    return true;
}

bool library_store_init() {
    if (s_initialized) return true;
    if (!s_model_mutex) s_model_mutex = xSemaphoreCreateMutex();
    littlefs_mutex_init();

    ensure_allocated();

    LittleFSLock lock;
    bool mounted = LittleFS.begin(false);
    if (!mounted && library_partition_blank()) {
        // A freshly erased board: nothing to lose, and without a filesystem
        // no edit could ever be saved.
        Serial.println("[STORE] spiffs partition has no filesystem; formatting...");
        mounted = LittleFS.format() && LittleFS.begin(false);
    }
    if (!mounted) {
        Serial.println("[STORE] LittleFS mount failed; partition holds data, not formatting; populating defaults in RAM");
        populate_defaults();
        s_initialized = true;
        return false;
    }

    if (!LittleFS.exists("/mf_local")) {
        LittleFS.mkdir("/mf_local");
    }

    bool live_preflight_ok = true;
    if (LittleFS.exists(LIBRARY_PATH) &&
        LittleFS.exists("/mf_local/library.json.bak")) {
        JsonDocument live_doc(card_json_allocator());
        if (!json_store_read_unrecovered(LIBRARY_PATH, live_doc) ||
            !library_document_valid(live_doc)) {
            Serial.println("[STORE] Invalid live library; preserving backup for recovery");
            live_preflight_ok = LittleFS.remove(LIBRARY_PATH);
        }
    }
    const bool recovered = live_preflight_ok && json_store_recover(LIBRARY_PATH);

    JsonDocument doc(card_json_allocator());
    bool loaded = false;
    if (recovered && LittleFS.exists(LIBRARY_PATH)) {
        if (json_store_read(LIBRARY_PATH, doc)) {
            loaded = deserialize_library(doc);
        }
    }

    if (!loaded) {
        if (!recovered) {
            Serial.println("[STORE] Recovery failed, serving defaults from RAM without persisting");
            populate_defaults();
            s_persist_blocked = true;
            s_initialized = true;
            return true;
        }
        Serial.println("[STORE] Library file not found or corrupted, creating defaults");
        populate_defaults();
        doc.clear();
        serialize_library(doc);
        json_store_write_atomic(LIBRARY_PATH, doc);
    } else {
        Serial.printf("[STORE] Loaded %u sections, %u items\n",
                      (unsigned)s_library->section_count, (unsigned)library_store_get_total_items());
    }

    s_initialized = true;
    return true;
}

bool library_store_save() {
    if (s_persist_blocked) return false;
    if (!s_initialized || !s_library) return false;
    JsonDocument doc(card_json_allocator());
    {
        if (xSemaphoreTake(s_model_mutex, pdMS_TO_TICKS(1000)) != pdTRUE) return false;
        serialize_library(doc);
        xSemaphoreGive(s_model_mutex);
    }

    LittleFSLock lock;
    return json_store_write_atomic(LIBRARY_PATH, doc);
}

static bool persist_or_restore() {
    if (library_store_save()) return true;

    JsonDocument disk_doc(card_json_allocator());
    {
        LittleFSLock lock;
        if (!json_store_read(LIBRARY_PATH, disk_doc) ||
            !library_document_valid(disk_doc)) {
            s_persist_blocked = true;
            Serial.println("[STORE] Save failed and disk restore was unavailable; writes blocked");
            return false;
        }
    }
    if (xSemaphoreTake(s_model_mutex, pdMS_TO_TICKS(2000)) != pdTRUE) {
        s_persist_blocked = true;
        return false;
    }
    const bool restored = deserialize_library(disk_doc);
    xSemaphoreGive(s_model_mutex);
    if (!restored) s_persist_blocked = true;
    Serial.println(restored
        ? "[STORE] Save failed; RAM restored from last committed library"
        : "[STORE] Save failed; RAM restore failed and writes were blocked");
    return false;
}

Library& library_store_get_library() {
    ensure_allocated();
    return *s_library;
}

Section* library_store_get_active_section() {
    ensure_allocated();
    if (!s_library || s_library->section_count == 0) return nullptr;
    if (s_library->active_section_idx >= s_library->section_count) {
        s_library->active_section_idx = 0;
    }
    return &s_library->sections[s_library->active_section_idx];
}

size_t library_store_get_total_items() {
    if (!s_library) return 0;
    size_t total = 0;
    for (size_t s = 0; s < s_library->section_count; ++s) {
        total += s_library->sections[s].item_count;
    }
    return total;
}

size_t library_store_get_used_bytes() {
    LittleFSLock lock;
    if (LittleFS.exists(LIBRARY_PATH)) {
        File f = LittleFS.open(LIBRARY_PATH, "r");
        if (f) {
            size_t sz = f.size();
            f.close();
            return sz;
        }
    }

    if (!s_library) return 0;
    size_t est = 64;
    for (size_t s = 0; s < s_library->section_count; ++s) {
        const Section& sec = s_library->sections[s];
        est += 64 + strlen(sec.name) + strlen(sec.id);
        for (size_t i = 0; i < sec.item_count; ++i) {
            est += 45 + strlen(sec.items[i].top) + strlen(sec.items[i].bottom) + strlen(sec.items[i].id);
        }
    }
    return est;
}

size_t library_store_get_free_bytes() {
    size_t used = library_store_get_used_bytes();
    return (used < MAX_STORAGE_BYTES) ? (MAX_STORAGE_BYTES - used) : 0;
}

bool library_store_copy_active_section_name(char* out_name, size_t capacity) {
    if (!out_name || capacity == 0) return false;
    out_name[0] = '\0';
    if (!s_library ||
        xSemaphoreTake(s_model_mutex, pdMS_TO_TICKS(200)) != pdTRUE) {
        return false;
    }
    const bool valid = s_library->section_count > 0 &&
        s_library->active_section_idx < s_library->section_count;
    if (valid) {
        snprintf(out_name, capacity, "%s",
                 s_library->sections[s_library->active_section_idx].name);
    }
    xSemaphoreGive(s_model_mutex);
    return valid;
}

bool library_store_set_active_section(uint8_t section_idx) {
    if (!s_library) return false;
    if (xSemaphoreTake(s_model_mutex, pdMS_TO_TICKS(200)) != pdTRUE) return false;
    if (section_idx < s_library->section_count) {
        s_library->active_section_idx = section_idx;
        xSemaphoreGive(s_model_mutex);
        return true;
    }
    xSemaphoreGive(s_model_mutex);
    return false;
}

bool library_store_next_section() {
    if (!s_library) return false;
    if (xSemaphoreTake(s_model_mutex, pdMS_TO_TICKS(200)) != pdTRUE) return false;
    if (s_library->section_count > 1) {
        s_library->active_section_idx = (s_library->active_section_idx + 1) % s_library->section_count;
        xSemaphoreGive(s_model_mutex);
        return true;
    }
    xSemaphoreGive(s_model_mutex);
    return false;
}

bool library_store_prev_section() {
    if (!s_library) return false;
    if (xSemaphoreTake(s_model_mutex, pdMS_TO_TICKS(200)) != pdTRUE) return false;
    if (s_library->section_count > 1) {
        s_library->active_section_idx = (s_library->active_section_idx == 0)
            ? (s_library->section_count - 1)
            : (s_library->active_section_idx - 1);
        xSemaphoreGive(s_model_mutex);
        return true;
    }
    xSemaphoreGive(s_model_mutex);
    return false;
}

bool library_store_get_active_section_settings(OrderMode* order,
                                               RevealMode* reveal,
                                               DwellMode* dwell,
                                               uint16_t* fixed_dwell_s,
                                               StudyMode* study_mode) {
    if (!order || !reveal || !dwell || !fixed_dwell_s || !study_mode ||
        !s_library) {
        return false;
    }
    if (xSemaphoreTake(s_model_mutex, pdMS_TO_TICKS(500)) != pdTRUE) {
        return false;
    }
    if (s_library->section_count == 0 ||
        s_library->active_section_idx >= s_library->section_count) {
        xSemaphoreGive(s_model_mutex);
        return false;
    }
    const Section& section =
        s_library->sections[s_library->active_section_idx];
    *order = section.order;
    *reveal = section.reveal;
    *dwell = section.dwell_mode;
    *fixed_dwell_s = section.fixed_dwell_s;
    *study_mode = section.study_mode;
    xSemaphoreGive(s_model_mutex);
    return true;
}

bool library_store_update_active_section_settings(OrderMode order,
                                                  RevealMode reveal,
                                                  DwellMode dwell,
                                                  StudyMode study_mode) {
    if (!s_library) return false;
    if (xSemaphoreTake(s_model_mutex, pdMS_TO_TICKS(1000)) != pdTRUE) {
        return false;
    }
    if (s_library->section_count == 0 ||
        s_library->active_section_idx >= s_library->section_count) {
        xSemaphoreGive(s_model_mutex);
        return false;
    }
    const uint8_t active_index = s_library->active_section_idx;
    Section& section = s_library->sections[active_index];
    const OrderMode previous_order = section.order;
    const RevealMode previous_reveal = section.reveal;
    const DwellMode previous_dwell = section.dwell_mode;
    const StudyMode previous_study = section.study_mode;
    section.order = order;
    section.reveal = reveal;
    section.dwell_mode = dwell;
    section.study_mode = study_mode;
    xSemaphoreGive(s_model_mutex);

    if (library_store_save()) return true;

    // Keep RAM and disk in agreement when persistence fails.
    if (xSemaphoreTake(s_model_mutex, pdMS_TO_TICKS(1000)) == pdTRUE) {
        Section& rollback = s_library->sections[active_index];
        rollback.order = previous_order;
        rollback.reveal = previous_reveal;
        rollback.dwell_mode = previous_dwell;
        rollback.study_mode = previous_study;
        xSemaphoreGive(s_model_mutex);
    }
    return false;
}

bool library_store_add_item(const char* section_id, const char* top, const char* bottom, bool enabled) {
    if (!top || !bottom) return false;
    if (strlen(top) == 0 && strlen(bottom) == 0) return false;
    if (!s_library) return false;

    if (xSemaphoreTake(s_model_mutex, pdMS_TO_TICKS(1000)) != pdTRUE) return false;

    Section* target_sec = nullptr;
    if (section_id && strlen(section_id) > 0) {
        for (size_t s = 0; s < s_library->section_count; ++s) {
            if (strcmp(s_library->sections[s].id, section_id) == 0) {
                target_sec = &s_library->sections[s];
                break;
            }
        }
    }
    if (!target_sec) {
        target_sec = library_store_get_active_section();
    }
    if (!target_sec || target_sec->item_count >= MAX_ITEMS) {
        xSemaphoreGive(s_model_mutex);
        return false;
    }

    // Check duplicate pair
    for (size_t i = 0; i < target_sec->item_count; ++i) {
        if (strcmp(target_sec->items[i].top, top) == 0 &&
            strcmp(target_sec->items[i].bottom, bottom) == 0) {
            xSemaphoreGive(s_model_mutex);
            return false; // 409 duplicate
        }
    }

    Item& item = target_sec->items[target_sec->item_count];
    generate_id(item.id, sizeof(item.id));
    snprintf(item.top, sizeof(item.top), "%s", top);
    snprintf(item.bottom, sizeof(item.bottom), "%s", bottom);
    item.enabled = enabled;
    item.order = target_sec->item_count;
    target_sec->item_count++;

    xSemaphoreGive(s_model_mutex);
    return persist_or_restore();
}

size_t library_store_add_items_batch(const char* section_id,
                                     const char* const* tops,
                                     const char* const* bottoms,
                                     const bool* enabled, size_t count,
                                     bool* persisted) {
    if (persisted) *persisted = false;
    if (!tops || !bottoms || !enabled || count == 0 || !s_library) return 0;
    if (xSemaphoreTake(s_model_mutex, pdMS_TO_TICKS(2000)) != pdTRUE) return 0;

    Section* target = nullptr;
    if (section_id && section_id[0] != '\0') {
        for (size_t index = 0; index < s_library->section_count; ++index) {
            if (strcmp(s_library->sections[index].id, section_id) == 0) {
                target = &s_library->sections[index];
                break;
            }
        }
    }
    if (!target && s_library->active_section_idx < s_library->section_count) {
        target = &s_library->sections[s_library->active_section_idx];
    }
    if (!target) {
        xSemaphoreGive(s_model_mutex);
        return 0;
    }

    size_t added = 0;
    for (size_t input = 0; input < count && target->item_count < MAX_ITEMS;
         ++input) {
        const char* top = tops[input] ? tops[input] : "";
        const char* bottom = bottoms[input] ? bottoms[input] : "";
        if ((!tops[input] || tops[input][0] == '\0') &&
            (!bottoms[input] || bottoms[input][0] == '\0')) continue;
        bool duplicate = false;
        for (size_t existing = 0; existing < target->item_count; ++existing) {
            if (strcmp(target->items[existing].top, top) == 0 &&
                strcmp(target->items[existing].bottom, bottom) == 0) {
                duplicate = true;
                break;
            }
        }
        if (duplicate) continue;
        Item& item = target->items[target->item_count];
        memset(&item, 0, sizeof(item));
        generate_id(item.id, sizeof(item.id));
        snprintf(item.top, sizeof(item.top), "%s", top);
        snprintf(item.bottom, sizeof(item.bottom), "%s", bottom);
        item.enabled = enabled[input];
        item.order = target->item_count;
        ++target->item_count;
        ++added;
    }
    xSemaphoreGive(s_model_mutex);

    if (added == 0) {
        if (persisted) *persisted = true;
        return 0;
    }
    const bool saved = persist_or_restore();
    if (persisted) *persisted = saved;
    return saved ? added : 0;
}

bool library_store_update_item(const char* id, const char* top, const char* bottom, bool enabled) {
    if (!id || !top || !bottom || !s_library) return false;
    if (xSemaphoreTake(s_model_mutex, pdMS_TO_TICKS(1000)) != pdTRUE) return false;

    for (size_t s = 0; s < s_library->section_count; ++s) {
        Section& sec = s_library->sections[s];
        for (size_t i = 0; i < sec.item_count; ++i) {
            if (strcmp(sec.items[i].id, id) == 0) {
                snprintf(sec.items[i].top, sizeof(sec.items[i].top), "%s", top);
                snprintf(sec.items[i].bottom, sizeof(sec.items[i].bottom), "%s", bottom);
                sec.items[i].enabled = enabled;
                xSemaphoreGive(s_model_mutex);
                return persist_or_restore();
            }
        }
    }
    xSemaphoreGive(s_model_mutex);
    return false;
}

bool library_store_delete_item(const char* id) {
    if (!id || !s_library) return false;
    if (xSemaphoreTake(s_model_mutex, pdMS_TO_TICKS(1000)) != pdTRUE) return false;

    for (size_t s = 0; s < s_library->section_count; ++s) {
        Section& sec = s_library->sections[s];
        for (size_t i = 0; i < sec.item_count; ++i) {
            if (strcmp(sec.items[i].id, id) == 0) {
                for (size_t j = i; j + 1 < sec.item_count; ++j) {
                    sec.items[j] = sec.items[j + 1];
                    sec.items[j].order = j;
                }
                sec.item_count--;
                xSemaphoreGive(s_model_mutex);
                return persist_or_restore();
            }
        }
    }
    xSemaphoreGive(s_model_mutex);
    return false;
}

bool library_store_delete_items(const char** ids, size_t count) {
    if (!ids || count == 0 || !s_library) return false;
    if (xSemaphoreTake(s_model_mutex, pdMS_TO_TICKS(1000)) != pdTRUE) return false;

    for (size_t s = 0; s < s_library->section_count; ++s) {
        Section& sec = s_library->sections[s];
        size_t write_idx = 0;
        for (size_t read_idx = 0; read_idx < sec.item_count; ++read_idx) {
            bool to_delete = false;
            for (size_t k = 0; k < count; ++k) {
                if (strcmp(sec.items[read_idx].id, ids[k]) == 0) {
                    to_delete = true;
                    break;
                }
            }
            if (!to_delete) {
                if (write_idx != read_idx) {
                    sec.items[write_idx] = sec.items[read_idx];
                }
                sec.items[write_idx].order = write_idx;
                write_idx++;
            }
        }
        sec.item_count = write_idx;
    }
    xSemaphoreGive(s_model_mutex);
    return persist_or_restore();
}

bool library_store_reorder_items(const char* section_id, const char** ids, size_t count) {
    if (!ids || count == 0 || !s_library) return false;
    if (xSemaphoreTake(s_model_mutex, pdMS_TO_TICKS(1000)) != pdTRUE) return false;

    Section* sec = nullptr;
    if (section_id && strlen(section_id) > 0) {
        for (size_t s = 0; s < s_library->section_count; ++s) {
            if (strcmp(s_library->sections[s].id, section_id) == 0) {
                sec = &s_library->sections[s];
                break;
            }
        }
    }
    if (!sec) sec = library_store_get_active_section();
    if (!sec) {
        xSemaphoreGive(s_model_mutex);
        return false;
    }

    Item reordered[MAX_ITEMS];
    size_t reordered_count = 0;

    for (size_t k = 0; k < count; ++k) {
        for (size_t i = 0; i < sec->item_count; ++i) {
            if (strcmp(sec->items[i].id, ids[k]) == 0) {
                reordered[reordered_count] = sec->items[i];
                reordered[reordered_count].order = reordered_count;
                reordered_count++;
                break;
            }
        }
    }

    // Add remaining items not specified in reorder list
    for (size_t i = 0; i < sec->item_count; ++i) {
        bool already = false;
        for (size_t r = 0; r < reordered_count; ++r) {
            if (strcmp(reordered[r].id, sec->items[i].id) == 0) {
                already = true;
                break;
            }
        }
        if (!already && reordered_count < MAX_ITEMS) {
            reordered[reordered_count] = sec->items[i];
            reordered[reordered_count].order = reordered_count;
            reordered_count++;
        }
    }

    sec->item_count = reordered_count;
    memcpy(sec->items, reordered, sizeof(Item) * reordered_count);

    xSemaphoreGive(s_model_mutex);
    return persist_or_restore();
}

bool library_store_select_section_by_id(const char* section_id) {
    if (!section_id || !s_library) return false;
    if (xSemaphoreTake(s_model_mutex, pdMS_TO_TICKS(500)) != pdTRUE) return false;
    for (size_t s = 0; s < s_library->section_count; ++s) {
        if (strcmp(s_library->sections[s].id, section_id) == 0) {
            s_library->active_section_idx = s;
            xSemaphoreGive(s_model_mutex);
            return true;
        }
    }
    xSemaphoreGive(s_model_mutex);
    return false;
}

bool library_store_create_section(const char* name, char* out_id, size_t id_cap) {
    if (!name || strlen(name) == 0 || !s_library) return false;
    if (xSemaphoreTake(s_model_mutex, pdMS_TO_TICKS(1000)) != pdTRUE) return false;
    if (s_library->section_count >= MAX_SECTIONS) {
        xSemaphoreGive(s_model_mutex);
        return false;
    }

    Section& sec = s_library->sections[s_library->section_count];
    memset(&sec, 0, sizeof(Section));
    generate_id(sec.id, sizeof(sec.id));
    if (out_id && id_cap > 0) {
        snprintf(out_id, id_cap, "%s", sec.id);
    }
    snprintf(sec.name, sizeof(sec.name), "%s", name);
    sec.order = ORDER_SEQUENTIAL;
    sec.reveal = REVEAL_ALWAYS;
    sec.transition = TRANSITION_CROSSFADE;
    sec.dwell_mode = DWELL_AUTO;
    sec.fixed_dwell_s = 10;
    sec.study_mode = STUDY_ALL;
    sec.item_count = 0;

    s_library->section_count++;
    xSemaphoreGive(s_model_mutex);
    return persist_or_restore();
}

bool library_store_rename_section(const char* section_id, const char* new_name) {
    if (!section_id || !new_name || strlen(new_name) == 0 || !s_library) return false;
    if (xSemaphoreTake(s_model_mutex, pdMS_TO_TICKS(1000)) != pdTRUE) return false;

    for (size_t s = 0; s < s_library->section_count; ++s) {
        if (strcmp(s_library->sections[s].id, section_id) == 0) {
            snprintf(s_library->sections[s].name, sizeof(s_library->sections[s].name), "%s", new_name);
            xSemaphoreGive(s_model_mutex);
            return persist_or_restore();
        }
    }
    xSemaphoreGive(s_model_mutex);
    return false;
}

bool library_store_delete_section(const char* section_id) {
    if (!section_id || !s_library) return false;
    if (xSemaphoreTake(s_model_mutex, pdMS_TO_TICKS(1000)) != pdTRUE) return false;
    if (s_library->section_count <= 1) {
        xSemaphoreGive(s_model_mutex);
        return false; // Cannot delete the only deck
    }

    for (size_t s = 0; s < s_library->section_count; ++s) {
        if (strcmp(s_library->sections[s].id, section_id) == 0) {
            for (size_t j = s; j + 1 < s_library->section_count; ++j) {
                s_library->sections[j] = s_library->sections[j + 1];
            }
            s_library->section_count--;
            if (s_library->active_section_idx >= s_library->section_count) {
                s_library->active_section_idx = 0;
            }
            xSemaphoreGive(s_model_mutex);
            return persist_or_restore();
        }
    }
    xSemaphoreGive(s_model_mutex);
    return false;
}

bool library_store_move_items(const char* src_section_id, const char* dst_section_id, const char** ids, size_t count) {
    if (!src_section_id || !dst_section_id || !ids || count == 0 || !s_library) return false;
    if (strcmp(src_section_id, dst_section_id) == 0) return true;
    if (xSemaphoreTake(s_model_mutex, pdMS_TO_TICKS(1000)) != pdTRUE) return false;

    Section* src_sec = nullptr;
    Section* dst_sec = nullptr;
    for (size_t s = 0; s < s_library->section_count; ++s) {
        if (strcmp(s_library->sections[s].id, src_section_id) == 0) src_sec = &s_library->sections[s];
        if (strcmp(s_library->sections[s].id, dst_section_id) == 0) dst_sec = &s_library->sections[s];
    }
    if (!src_sec || !dst_sec) {
        xSemaphoreGive(s_model_mutex);
        return false;
    }

    size_t write_idx = 0;
    for (size_t read_idx = 0; read_idx < src_sec->item_count; ++read_idx) {
        bool to_move = false;
        for (size_t k = 0; k < count; ++k) {
            if (strcmp(src_sec->items[read_idx].id, ids[k]) == 0) {
                to_move = true;
                break;
            }
        }
        if (to_move) {
            if (dst_sec->item_count < MAX_ITEMS) {
                dst_sec->items[dst_sec->item_count] = src_sec->items[read_idx];
                dst_sec->items[dst_sec->item_count].order = dst_sec->item_count;
                dst_sec->item_count++;
            }
        } else {
            if (write_idx != read_idx) {
                src_sec->items[write_idx] = src_sec->items[read_idx];
            }
            src_sec->items[write_idx].order = write_idx;
            write_idx++;
        }
    }
    src_sec->item_count = write_idx;

    xSemaphoreGive(s_model_mutex);
    return persist_or_restore();
}

bool library_store_update_item_full(const char* id, const char* top, const char* bottom, bool enabled, bool starred, uint8_t difficulty) {
    if (!id || !top || !bottom || !s_library) return false;
    if (xSemaphoreTake(s_model_mutex, pdMS_TO_TICKS(1000)) != pdTRUE) return false;

    for (size_t s = 0; s < s_library->section_count; ++s) {
        Section& sec = s_library->sections[s];
        for (size_t i = 0; i < sec.item_count; ++i) {
            if (strcmp(sec.items[i].id, id) == 0) {
                snprintf(sec.items[i].top, sizeof(sec.items[i].top), "%s", top);
                snprintf(sec.items[i].bottom, sizeof(sec.items[i].bottom), "%s", bottom);
                sec.items[i].enabled = enabled;
                sec.items[i].starred = starred;
                sec.items[i].difficulty = difficulty;
                xSemaphoreGive(s_model_mutex);
                return persist_or_restore();
            }
        }
    }
    xSemaphoreGive(s_model_mutex);
    return false;
}

bool library_store_set_items_enabled(const char* const* ids, size_t count,
                                     bool enabled) {
    if (!ids || count == 0 || !s_library) return false;
    if (xSemaphoreTake(s_model_mutex, pdMS_TO_TICKS(1000)) != pdTRUE) {
        return false;
    }

    size_t matched = 0;
    bool changed = false;
    for (size_t section_idx = 0; section_idx < s_library->section_count;
         ++section_idx) {
        Section& section = s_library->sections[section_idx];
        for (size_t item_idx = 0; item_idx < section.item_count; ++item_idx) {
            for (size_t id_idx = 0; id_idx < count; ++id_idx) {
                if (ids[id_idx] &&
                    strcmp(section.items[item_idx].id, ids[id_idx]) == 0) {
                    ++matched;
                    if (section.items[item_idx].enabled != enabled) {
                        section.items[item_idx].enabled = enabled;
                        changed = true;
                    }
                    break;
                }
            }
        }
    }
    xSemaphoreGive(s_model_mutex);

    if (matched == 0) return false;
    return !changed || persist_or_restore();
}

bool library_store_toggle_item(const char* id) {
    if (!id || !s_library) return false;
    if (xSemaphoreTake(s_model_mutex, pdMS_TO_TICKS(1000)) != pdTRUE) return false;

    for (size_t s = 0; s < s_library->section_count; ++s) {
        Section& sec = s_library->sections[s];
        for (size_t i = 0; i < sec.item_count; ++i) {
            if (strcmp(sec.items[i].id, id) == 0) {
                sec.items[i].enabled = !sec.items[i].enabled;
                xSemaphoreGive(s_model_mutex);
                return persist_or_restore();
            }
        }
    }
    xSemaphoreGive(s_model_mutex);
    return false;
}

bool library_store_toggle_item_star(const char* id) {
    if (!id || !s_library) return false;
    if (xSemaphoreTake(s_model_mutex, pdMS_TO_TICKS(1000)) != pdTRUE) return false;

    for (size_t s = 0; s < s_library->section_count; ++s) {
        Section& sec = s_library->sections[s];
        for (size_t i = 0; i < sec.item_count; ++i) {
            if (strcmp(sec.items[i].id, id) == 0) {
                sec.items[i].starred = !sec.items[i].starred;
                xSemaphoreGive(s_model_mutex);
                return persist_or_restore();
            }
        }
    }
    xSemaphoreGive(s_model_mutex);
    return false;
}

bool library_store_import_json(const JsonDocument& doc) {
    if (xSemaphoreTake(s_model_mutex, pdMS_TO_TICKS(2000)) != pdTRUE) return false;
    const bool ok = deserialize_library(doc);
    xSemaphoreGive(s_model_mutex);
    if (ok) {
        return persist_or_restore();
    }
    return false;
}

namespace {

// Adapts an Arduino Print to the library_export Sink concept.
struct PrintSink {
    Print& out;
    void write(const char* data, size_t length) {
        out.write(reinterpret_cast<const uint8_t*>(data), length);
    }
};

}  // namespace

bool library_store_export_stream(Print& out) {
    if (!s_library) return false;
    if (xSemaphoreTake(s_model_mutex, pdMS_TO_TICKS(1000)) != pdTRUE) return false;
    PrintSink sink{out};
    library_export::write_library(sink, *s_library);
    xSemaphoreGive(s_model_mutex);
    return true;
}

static uint32_t calculate_adaptive_dwell(const char* top, const char* bottom) {
    size_t len_top = strlen(top);
    size_t len_bot = strlen(bottom);
    size_t max_len = (len_top > len_bot) ? len_top : len_bot;
    int32_t dwell = 2500 + 55 * static_cast<int32_t>(max_len);
    if (dwell < 5000) dwell = 5000;
    if (dwell > 20000) dwell = 20000;
    return static_cast<uint32_t>(dwell);
}

bool library_store_get_snapshot(uint8_t section_idx, uint16_t item_idx, DisplaySnapshot& out_snapshot) {
    if (!s_library) return false;
    if (xSemaphoreTake(s_model_mutex, pdMS_TO_TICKS(50)) != pdTRUE) return false;

    if (section_idx >= s_library->section_count) {
        xSemaphoreGive(s_model_mutex);
        return false;
    }
    const Section& sec = s_library->sections[section_idx];
    if (item_idx >= sec.item_count) {
        xSemaphoreGive(s_model_mutex);
        return false;
    }

    const Item& item = sec.items[item_idx];
    snprintf(out_snapshot.top, sizeof(out_snapshot.top), "%s", item.top);
    snprintf(out_snapshot.bottom, sizeof(out_snapshot.bottom), "%s", item.bottom);
    out_snapshot.has_bottom = (strlen(item.bottom) > 0);
    out_snapshot.bottom_revealed = (sec.reveal == REVEAL_ALWAYS);
    out_snapshot.transition = sec.transition;

    if (sec.dwell_mode == DWELL_FIXED && sec.fixed_dwell_s > 0) {
        out_snapshot.dwell_ms = sec.fixed_dwell_s * 1000;
    } else {
        out_snapshot.dwell_ms = calculate_adaptive_dwell(item.top, item.bottom);
    }

    xSemaphoreGive(s_model_mutex);
    return true;
}

uint16_t library_store_get_enabled_item_indices(uint8_t section_idx, uint16_t* out_indices, uint16_t max_count) {
    if (!out_indices || max_count == 0 || !s_library) return 0;
    if (xSemaphoreTake(s_model_mutex, pdMS_TO_TICKS(50)) != pdTRUE) return 0;

    if (section_idx >= s_library->section_count) {
        xSemaphoreGive(s_model_mutex);
        return 0;
    }
    const Section& sec = s_library->sections[section_idx];
    uint16_t count = 0;

    if (sec.study_mode == STUDY_STARRED_ONLY) {
        for (uint16_t i = 0; i < sec.item_count && count < max_count; ++i) {
            if (sec.items[i].enabled && sec.items[i].starred) {
                out_indices[count++] = i;
            }
        }
        // Fallback to all enabled if no items are starred
        if (count == 0) {
            for (uint16_t i = 0; i < sec.item_count && count < max_count; ++i) {
                if (sec.items[i].enabled) {
                    out_indices[count++] = i;
                }
            }
        }
    } else if (sec.study_mode == STUDY_WEIGHTED_SRS) {
        for (uint16_t i = 0; i < sec.item_count && count < max_count; ++i) {
            if (sec.items[i].enabled) {
                uint8_t tickets = (sec.items[i].difficulty == 1) ? 3 : ((sec.items[i].difficulty == 2) ? 1 : 2);
                for (uint8_t t = 0; t < tickets && count < max_count; ++t) {
                    out_indices[count++] = i;
                }
            }
        }
    } else {
        for (uint16_t i = 0; i < sec.item_count && count < max_count; ++i) {
            if (sec.items[i].enabled) {
                out_indices[count++] = i;
            }
        }
    }

    xSemaphoreGive(s_model_mutex);
    return count;
}
