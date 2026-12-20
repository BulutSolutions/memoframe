#pragma once

#include "model.h"
#include <lvgl.h>

struct CycleEngineStatus {
    char section_name[SECTION_NAME_MAX];
    uint16_t card_position;
    uint16_t card_count;
    bool has_hidden_answer;
};

void cycle_engine_init(lv_obj_t* parent);
void cycle_engine_tick();

// Interactive controls
void cycle_engine_next();
void cycle_engine_prev();
void cycle_engine_tap();
void cycle_engine_reveal();
void cycle_engine_preview_item(const char* item_id);
void cycle_engine_notify_library_changed();
void cycle_engine_set_text_colors(uint32_t top_color_hex,
                                  uint32_t bottom_color_hex);
void cycle_engine_set_global_transition(TransitionType transition);
void cycle_engine_set_paused(bool paused);
void cycle_engine_set_hud_visible(bool visible);
void cycle_engine_reset_dwell();

// Status queries
bool cycle_engine_is_bottom_revealed();
bool cycle_engine_is_transitioning();
bool cycle_engine_get_status(CycleEngineStatus* out_status);
