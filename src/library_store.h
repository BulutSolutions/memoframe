#pragma once

#include "model.h"
#include <ArduinoJson.h>

class Print;

bool library_store_init();
bool library_store_save();

// Accessors (thread-safe / mutex protected)
Library& library_store_get_library();
Section* library_store_get_active_section();
size_t library_store_get_total_items();
size_t library_store_get_used_bytes();
size_t library_store_get_free_bytes();
bool library_store_copy_active_section_name(char* out_name, size_t capacity);

// Section & Item operations
bool library_store_set_active_section(uint8_t section_idx);
bool library_store_select_section_by_id(const char* section_id);
bool library_store_next_section();
bool library_store_prev_section();
bool library_store_get_active_section_settings(OrderMode* order,
                                               RevealMode* reveal,
                                               DwellMode* dwell,
                                               uint16_t* fixed_dwell_s,
                                               StudyMode* study_mode);
bool library_store_update_active_section_settings(OrderMode order,
                                                  RevealMode reveal,
                                                  DwellMode dwell,
                                                  StudyMode study_mode);
bool library_store_create_section(const char* name, char* out_id, size_t id_cap);
bool library_store_rename_section(const char* section_id, const char* new_name);
bool library_store_delete_section(const char* section_id);
bool library_store_move_items(const char* src_section_id, const char* dst_section_id, const char** ids, size_t count);

bool library_store_add_item(const char* section_id, const char* top, const char* bottom, bool enabled);
size_t library_store_add_items_batch(const char* section_id,
                                     const char* const* tops,
                                     const char* const* bottoms,
                                     const bool* enabled, size_t count,
                                     bool* persisted);
bool library_store_update_item(const char* id, const char* top, const char* bottom, bool enabled);
bool library_store_update_item_full(const char* id, const char* top, const char* bottom, bool enabled, bool starred, uint8_t difficulty);
bool library_store_set_items_enabled(const char* const* ids, size_t count,
                                     bool enabled);
bool library_store_delete_item(const char* id);
bool library_store_delete_items(const char** ids, size_t count);
bool library_store_reorder_items(const char* section_id, const char** ids, size_t count);
bool library_store_toggle_item(const char* id);
bool library_store_toggle_item_star(const char* id);

// Import / Export
bool library_store_import_json(const JsonDocument& doc);
// Streams the whole library as JSON straight to `out`, without ever building a
// full-library JsonDocument or String. A 16-section x 500-item library is
// several megabytes of text, so the old build-then-send export was an OOM
// waiting to happen. The model mutex is held for the entire stream so the
// exported file is a consistent snapshot; that means a slow client can stall
// writers for the duration of the download.
bool library_store_export_stream(Print& out);

// Snapshot for display task (zero-alloc atomic copy)
bool library_store_get_snapshot(uint8_t section_idx, uint16_t item_idx, DisplaySnapshot& out_snapshot);
uint16_t library_store_get_enabled_item_indices(uint8_t section_idx, uint16_t* out_indices, uint16_t max_count);
