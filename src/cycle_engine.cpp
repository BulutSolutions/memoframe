#include "cycle_engine.h"
#include "library_store.h"
#include "fonts.h"
#include "text_fit.h"
#include "ui_theme.h"
#include "settings_store.h"
#include "splash_screen.h"
#include <Arduino.h>

namespace {

constexpr int32_t SCREEN_W = 480;
constexpr int32_t SCREEN_H = 480;
constexpr int32_t MARQUEE_W = 368;  // Rounded-screen safe width at y=120/360
constexpr uint16_t MARQUEE_FONT_PX = 52;
constexpr uint32_t MARQUEE_DWELL_PAD_MS = 1200;

lv_obj_t* s_container = nullptr;
lv_obj_t* s_top_label = nullptr;
lv_obj_t* s_divider = nullptr;
lv_obj_t* s_bottom_label = nullptr;
lv_obj_t* s_reveal_hint = nullptr;
lv_obj_t* s_empty_hint = nullptr;

DisplaySnapshot s_current_snapshot = {};
uint16_t s_deck[MAX_ITEMS] = {};
uint16_t s_deck_size = 0;
uint16_t s_deck_pos = 0;
uint8_t s_current_section_idx = 0;
uint8_t s_rendered_section_idx = UINT8_MAX;
uint16_t s_rendered_item_idx = UINT16_MAX;

uint32_t s_dwell_start_ms = 0;
bool s_bottom_revealed = true;
bool s_is_transitioning = false;
bool s_is_paused = false;
uint32_t s_pause_tick_ms = 0;  // last tick while paused: the dwell start moves with it so a pause keeps the remaining dwell
lv_color_t s_accent_color;
lv_color_t s_top_color;
TransitionType s_global_transition = TRANSITION_CROSSFADE;
// +1: next card (swipe left, content travels left); -1: previous card
// (swipe right, content travels right).
int8_t s_slide_direction = 1;

int8_t s_jitter_x = 0;
int8_t s_jitter_y = 0;
bool s_hud_visible_layout = false;

static volatile bool s_pending_library_changed = false;
static volatile bool s_pending_preview = false;
static char s_pending_preview_id[ITEM_ID_MAX] = {};
static portMUX_TYPE s_engine_notify_mux = portMUX_INITIALIZER_UNLOCKED;

void fisher_yates_shuffle(uint16_t* arr, uint16_t n) {
    if (n <= 1) return;
    for (uint16_t i = n - 1; i > 0; --i) {
        uint16_t j = esp_random() % (i + 1);
        uint16_t temp = arr[i];
        arr[i] = arr[j];
        arr[j] = temp;
    }
}

bool rebuild_deck(bool keep_current_if_possible = false) {
    Section* sec = library_store_get_active_section();
    if (!sec) {
        s_deck_size = 0;
        s_deck_pos = 0;
        return false;
    }

    s_current_section_idx = library_store_get_library().active_section_idx;
    s_deck_size = library_store_get_enabled_item_indices(s_current_section_idx, s_deck, MAX_ITEMS);
    s_deck_pos = 0;

    if (s_deck_size > 0 && sec->order == ORDER_SHUFFLE) {
        fisher_yates_shuffle(s_deck, s_deck_size);
    }

    if (keep_current_if_possible &&
        s_rendered_section_idx == s_current_section_idx &&
        s_rendered_item_idx != UINT16_MAX) {
        for (uint16_t i = 0; i < s_deck_size; ++i) {
            if (s_deck[i] == s_rendered_item_idx) {
                s_deck_pos = i;
                return true;
            }
        }
    }
    return false;
}

void update_jitter() {
    // Burn-in mitigation: ±3 px offset
    s_jitter_x = static_cast<int8_t>((esp_random() % 7) - 3);
    s_jitter_y = static_cast<int8_t>((esp_random() % 7) - 3);
}

void update_empty_hint() {
    if (!s_empty_hint) return;

    char deck_name[SECTION_NAME_MAX] = {};
    if (!library_store_copy_active_section_name(deck_name,
                                                sizeof(deck_name)) ||
        deck_name[0] == '\0') {
        snprintf(deck_name, sizeof(deck_name), "%s", "Active deck");
    }

    char hint[SECTION_NAME_MAX + 96] = {};
    snprintf(hint, sizeof(hint),
             "MemoFrame\n\nNo active cards\nin \"%.48s\".\n\nAdd or enable cards\nfrom web manager.",
             deck_name);
    lv_label_set_text(s_empty_hint, hint);
}

void apply_card_layout() {
    if (!s_container) return;
    const int16_t top_y_offset = s_hud_visible_layout ? -90 : -120;
    const int16_t bottom_y_offset = s_hud_visible_layout ? 90 : 120;

    if (!s_current_snapshot.has_bottom) {
        lv_obj_align(s_top_label, LV_ALIGN_CENTER, s_jitter_x, s_jitter_y);
    } else {
        lv_obj_align(s_top_label, LV_ALIGN_CENTER, s_jitter_x, top_y_offset + s_jitter_y);
        lv_obj_align(s_divider, LV_ALIGN_CENTER, 0, 0);
        if (s_current_snapshot.bottom_revealed) {
            lv_obj_align(s_bottom_label, LV_ALIGN_CENTER, s_jitter_x, bottom_y_offset + s_jitter_y);
        } else {
            lv_obj_align(s_reveal_hint, LV_ALIGN_CENTER, s_jitter_x, bottom_y_offset + s_jitter_y);
        }
    }
}

void render_snapshot(const DisplaySnapshot& snap) {
    if (!s_container) return;

    if (strlen(snap.top) == 0 && strlen(snap.bottom) == 0) {
        // Empty deck hint
        update_empty_hint();
        lv_obj_add_flag(s_top_label, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s_divider, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s_bottom_label, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s_reveal_hint, LV_OBJ_FLAG_HIDDEN);
        if (s_empty_hint) lv_obj_remove_flag(s_empty_hint, LV_OBJ_FLAG_HIDDEN);
        return;
    }

    if (s_empty_hint) lv_obj_add_flag(s_empty_hint, LV_OBJ_FLAG_HIDDEN);

    update_jitter();

    if (!snap.has_bottom) {
        // Single zone hero layout
        lv_obj_remove_flag(s_top_label, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s_divider, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s_bottom_label, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s_reveal_hint, LV_OBJ_FLAG_HIDDEN);

        const uint32_t top_cycle = text_marquee_apply(
            s_top_label, snap.top, font_get, MARQUEE_W, MARQUEE_FONT_PX);
        if (top_cycle > 0 &&
            s_current_snapshot.dwell_ms < top_cycle + MARQUEE_DWELL_PAD_MS) {
            s_current_snapshot.dwell_ms = top_cycle + MARQUEE_DWELL_PAD_MS;
        }
    } else {
        // Two zone layout
        lv_obj_remove_flag(s_top_label, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(s_divider, LV_OBJ_FLAG_HIDDEN);

        // Top zone
        const uint32_t top_cycle = text_marquee_apply(
            s_top_label, snap.top, font_get, MARQUEE_W, MARQUEE_FONT_PX);
        if (top_cycle > 0 &&
            s_current_snapshot.dwell_ms < top_cycle + MARQUEE_DWELL_PAD_MS) {
            s_current_snapshot.dwell_ms = top_cycle + MARQUEE_DWELL_PAD_MS;
        }

        // Bottom zone
        if (snap.bottom_revealed) {
            lv_obj_remove_flag(s_bottom_label, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(s_reveal_hint, LV_OBJ_FLAG_HIDDEN);

            const uint32_t bottom_cycle = text_marquee_apply(
                s_bottom_label, snap.bottom, font_get, MARQUEE_W,
                MARQUEE_FONT_PX);
            const uint32_t longest_cycle =
                top_cycle > bottom_cycle ? top_cycle : bottom_cycle;
            if (longest_cycle > 0 && s_current_snapshot.dwell_ms <
                    longest_cycle + MARQUEE_DWELL_PAD_MS) {
                s_current_snapshot.dwell_ms =
                    longest_cycle + MARQUEE_DWELL_PAD_MS;
            }
        } else {
            lv_obj_add_flag(s_bottom_label, LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(s_reveal_hint, LV_OBJ_FLAG_HIDDEN);
        }
    }
    apply_card_layout();
}

void anim_opa_cb(void* var, int32_t val) {
    lv_obj_set_style_opa(static_cast<lv_obj_t*>(var), val, 0);
}

void anim_x_cb(void* var, int32_t val) {
    lv_obj_set_x(static_cast<lv_obj_t*>(var), val);
}

void anim_fade_in_ready_cb(lv_anim_t* a) {
    s_is_transitioning = false;
    s_dwell_start_ms = millis();
}

void anim_fade_out_ready_cb(lv_anim_t* a) {
    render_snapshot(s_current_snapshot);

    // Fade In 250 ms
    lv_anim_t in_anim;
    lv_anim_init(&in_anim);
    lv_anim_set_var(&in_anim, s_container);
    lv_anim_set_values(&in_anim, 0, LV_OPA_COVER);
    lv_anim_set_duration(&in_anim, 250);
    lv_anim_set_exec_cb(&in_anim, anim_opa_cb);
    lv_anim_set_completed_cb(&in_anim, anim_fade_in_ready_cb);
    lv_anim_start(&in_anim);
}

void anim_slide_in_ready_cb(lv_anim_t*) {
    lv_obj_set_x(s_container, 0);
    s_is_transitioning = false;
    s_dwell_start_ms = millis();
}

void anim_slide_out_ready_cb(lv_anim_t*) {
    render_snapshot(s_current_snapshot);
    const int32_t incoming_start = s_slide_direction > 0
        ? SCREEN_W : -SCREEN_W;
    lv_obj_set_x(s_container, incoming_start);
    lv_anim_t in_anim;
    lv_anim_init(&in_anim);
    lv_anim_set_var(&in_anim, s_container);
    lv_anim_set_values(&in_anim, incoming_start, 0);
    lv_anim_set_duration(&in_anim, 260);
    lv_anim_set_exec_cb(&in_anim, anim_x_cb);
    lv_anim_set_completed_cb(&in_anim, anim_slide_in_ready_cb);
    lv_anim_start(&in_anim);
}

void cancel_container_transition() {
    if (!s_container) return;
    lv_anim_delete(s_container, anim_opa_cb);
    lv_anim_delete(s_container, anim_x_cb);
    lv_obj_set_style_opa(s_container, LV_OPA_COVER, 0);
    lv_obj_set_x(s_container, 0);
    s_is_transitioning = false;
}

void transition_to_snapshot(const DisplaySnapshot& snap, int8_t slide_direction = 1) {
    // A model update can arrive while the previous card is fading. Coalesce
    // the old animation before changing the shared snapshot so its completion
    // callback cannot render a stale/intermediate state.
    cancel_container_transition();
    s_slide_direction = slide_direction < 0 ? -1 : 1;
    s_current_snapshot = snap;
    if (snap.top[0] != '\0' || snap.bottom[0] != '\0') {
        s_current_snapshot.transition = s_global_transition;
    }
    s_bottom_revealed = snap.bottom_revealed;

    if (s_current_snapshot.transition == TRANSITION_NONE) {
        render_snapshot(s_current_snapshot);
        s_is_transitioning = false;
        s_dwell_start_ms = millis();
        return;
    }


    if (s_current_snapshot.transition == TRANSITION_SLIDE) {
        s_is_transitioning = true;
        lv_anim_t out_anim;
        lv_anim_init(&out_anim);
        lv_anim_set_var(&out_anim, s_container);
        const int32_t outgoing_end = s_slide_direction > 0
            ? -SCREEN_W : SCREEN_W;
        lv_anim_set_values(&out_anim, 0, outgoing_end);
        lv_anim_set_duration(&out_anim, 260);
        lv_anim_set_exec_cb(&out_anim, anim_x_cb);
        lv_anim_set_completed_cb(&out_anim, anim_slide_out_ready_cb);
        lv_anim_start(&out_anim);
        return;
    }

    s_is_transitioning = true;
    // Fade Out 200 ms
    lv_anim_t out_anim;
    lv_anim_init(&out_anim);
    lv_anim_set_var(&out_anim, s_container);
    lv_anim_set_values(&out_anim, LV_OPA_COVER, 0);
    lv_anim_set_duration(&out_anim, 200);
    lv_anim_set_exec_cb(&out_anim, anim_opa_cb);
    lv_anim_set_completed_cb(&out_anim, anim_fade_out_ready_cb);
    lv_anim_start(&out_anim);
}

void load_item_at_cursor(int8_t slide_direction = 1) {
    if (s_deck_size == 0) {
        rebuild_deck();
    }

    if (s_deck_size == 0) {
        const bool had_visible_card =
            s_current_snapshot.top[0] != '\0' ||
            s_current_snapshot.bottom[0] != '\0';
        DisplaySnapshot empty_snap = {};
        empty_snap.top[0] = '\0';
        empty_snap.bottom[0] = '\0';
        empty_snap.has_bottom = false;
        empty_snap.bottom_revealed = true;
        empty_snap.dwell_ms = 10000;
        empty_snap.transition = had_visible_card
            ? s_global_transition : TRANSITION_NONE;
        s_rendered_section_idx = UINT8_MAX;
        s_rendered_item_idx = UINT16_MAX;
        transition_to_snapshot(empty_snap);
        return;
    }

    if (s_deck_pos >= s_deck_size) {
        const uint16_t previous_last = s_deck_size > 0
            ? s_deck[s_deck_size - 1] : 0;
        s_deck_pos = 0;
        Section* sec = library_store_get_active_section();
        if (sec && sec->order == ORDER_SHUFFLE) {
            fisher_yates_shuffle(s_deck, s_deck_size);
            if (s_deck_size > 1 && s_deck[0] == previous_last) {
                const uint16_t swap_index = 1 + (esp_random() % (s_deck_size - 1));
                const uint16_t temp = s_deck[0];
                s_deck[0] = s_deck[swap_index];
                s_deck[swap_index] = temp;
            }
        }
    }

    uint16_t item_idx = s_deck[s_deck_pos];
    DisplaySnapshot snap = {};
    if (library_store_get_snapshot(s_current_section_idx, item_idx, snap)) {
        s_rendered_section_idx = s_current_section_idx;
        s_rendered_item_idx = item_idx;
        transition_to_snapshot(snap, slide_direction);
    }
}

} // namespace

void cycle_engine_init(lv_obj_t* parent) {
    const DisplaySettings display_settings = settings_store_snapshot();
    s_top_color = lv_color_hex(display_settings.top_text_rgb);
    s_accent_color = lv_color_hex(display_settings.bottom_text_rgb);

    s_container = lv_obj_create(parent);
    lv_obj_set_size(s_container, SCREEN_W, SCREEN_H);
    lv_obj_set_style_bg_color(s_container, ui_theme_black(), 0);
    lv_obj_set_style_border_width(s_container, 0, 0);
    lv_obj_set_style_pad_all(s_container, 0, 0);
    lv_obj_set_style_shadow_width(s_container, 0, 0);
    lv_obj_set_scrollbar_mode(s_container, LV_SCROLLBAR_MODE_OFF);
    lv_obj_clear_flag(s_container, LV_OBJ_FLAG_SCROLLABLE);

    // Top Label
    s_top_label = lv_label_create(s_container);
    lv_obj_set_style_text_color(s_top_label, s_top_color, 0);
    lv_obj_set_style_text_align(s_top_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(s_top_label, LV_LABEL_LONG_SCROLL_CIRCULAR);

    // Divider Line (1px height)
    s_divider = lv_obj_create(s_container);
    lv_obj_set_size(s_divider, SCREEN_W - 80, 1);
    lv_obj_set_style_bg_color(s_divider, ui_theme_surface_border(), 0);
    lv_obj_set_style_bg_opa(s_divider, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_divider, 0, 0);
    lv_obj_clear_flag(s_divider, LV_OBJ_FLAG_SCROLLABLE);

    // Bottom Label
    s_bottom_label = lv_label_create(s_container);
    lv_obj_set_style_text_color(s_bottom_label, s_accent_color, 0);
    lv_obj_set_style_text_align(s_bottom_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(s_bottom_label, LV_LABEL_LONG_SCROLL_CIRCULAR);

    // Reveal Hint Label
    s_reveal_hint = lv_label_create(s_container);
    lv_label_set_text(s_reveal_hint, "tap to reveal");
    lv_obj_set_style_text_color(s_reveal_hint, ui_theme_text_secondary(), 0);
    lv_obj_set_style_text_align(s_reveal_hint, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(s_reveal_hint, &lv_font_montserrat_14, 0);
    lv_obj_add_flag(s_reveal_hint, LV_OBJ_FLAG_HIDDEN);

    // Empty Hint Label
    s_empty_hint = lv_label_create(s_container);
    lv_label_set_text(s_empty_hint,
                      "MemoFrame\n\nNo active cards.\nAdd or enable cards from web manager.");
    lv_obj_set_style_text_color(s_empty_hint, ui_theme_text_secondary(), 0);
    lv_obj_set_style_text_align(s_empty_hint, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(s_empty_hint, &lv_font_montserrat_24, 0);
    lv_obj_set_width(s_empty_hint, 400);
    lv_label_set_long_mode(s_empty_hint, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(s_empty_hint, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(s_empty_hint, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_flag(s_empty_hint, LV_OBJ_FLAG_HIDDEN);

    rebuild_deck();
    load_item_at_cursor();
}

void cycle_engine_tick() {
    bool do_rebuild = false;
    bool do_preview = false;
    char preview_id[ITEM_ID_MAX] = {};

    portENTER_CRITICAL(&s_engine_notify_mux);
    if (s_pending_library_changed) {
        s_pending_library_changed = false;
        do_rebuild = true;
    }
    if (s_pending_preview) {
        s_pending_preview = false;
        snprintf(preview_id, sizeof(preview_id), "%s", s_pending_preview_id);
        do_preview = true;
    }
    portEXIT_CRITICAL(&s_engine_notify_mux);

    if (do_rebuild) {
        const bool kept_current = rebuild_deck(true);
        // A bulk operation must not disturb a card that is still active. If
        // the current card was removed, or an empty deck became active, make
        // exactly one coalesced transition to the new canonical snapshot.
        if (!kept_current) load_item_at_cursor();
    }

    if (do_preview && strlen(preview_id) > 0) {
        Section* sec = library_store_get_active_section();
        if (sec) {
            for (uint16_t i = 0; i < sec->item_count; ++i) {
                if (strcmp(sec->items[i].id, preview_id) == 0) {
                    DisplaySnapshot snap = {};
                    if (library_store_get_snapshot(s_current_section_idx, i, snap)) {
                        snap.bottom_revealed = true;
                        s_rendered_section_idx = s_current_section_idx;
                        s_rendered_item_idx = i;
                        for (uint16_t d = 0; d < s_deck_size; ++d) {
                            if (s_deck[d] == i) {
                                s_deck_pos = d;
                                break;
                            }
                        }
                        transition_to_snapshot(snap);
                    }
                    break;
                }
            }
        }
    }

    if (s_is_paused) {
        // Paused (Settings, full clock, System Menu): hold the elapsed dwell, so the card does not change the
        // instant the pause ends.
        const uint32_t now = millis();
        s_dwell_start_ms += now - s_pause_tick_ms;
        s_pause_tick_ms = now;
        return;
    }
    if (s_is_transitioning) return;
    if (s_deck_size == 0) return;

    // While the splash screen is visible, keep dwell anchored to current time
    // so the first card never immediately transitions when dismissed!
    if (splash_screen_is_active()) {
        s_dwell_start_ms = millis();
        return;
    }

    // In tap-to-reveal mode, pause the timer while unrevealed!
    if (!s_bottom_revealed) {
        return;
    }

    uint32_t now = millis();
    if (now - s_dwell_start_ms >= s_current_snapshot.dwell_ms) {
        cycle_engine_next();
    }
}

void cycle_engine_reset_dwell() {
    cancel_container_transition();
    s_dwell_start_ms = millis();
}

void cycle_engine_next() {
    if (s_is_transitioning) return;
    s_deck_pos++;
    load_item_at_cursor(1);
}

void cycle_engine_prev() {
    if (s_is_transitioning) return;
    if (s_deck_pos == 0) {
        s_deck_pos = (s_deck_size > 0) ? (s_deck_size - 1) : 0;
    } else {
        s_deck_pos--;
    }
    load_item_at_cursor(-1);
}

void cycle_engine_reveal() {
    if (!s_current_snapshot.has_bottom || s_bottom_revealed) return;

    s_bottom_revealed = true;
    s_current_snapshot.bottom_revealed = true;

    lv_obj_remove_flag(s_bottom_label, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_reveal_hint, LV_OBJ_FLAG_HIDDEN);

    const uint32_t bottom_cycle = text_marquee_apply(
        s_bottom_label, s_current_snapshot.bottom, font_get, MARQUEE_W,
        MARQUEE_FONT_PX);
    if (bottom_cycle > 0 && s_current_snapshot.dwell_ms <
            bottom_cycle + MARQUEE_DWELL_PAD_MS) {
        s_current_snapshot.dwell_ms =
            bottom_cycle + MARQUEE_DWELL_PAD_MS;
    }
    lv_obj_align(s_bottom_label, LV_ALIGN_CENTER, s_jitter_x, (s_hud_visible_layout ? 90 : 120) + s_jitter_y);

    // Fade bottom label in
    lv_anim_t in_anim;
    lv_anim_init(&in_anim);
    lv_anim_set_var(&in_anim, s_bottom_label);
    lv_anim_set_values(&in_anim, 0, LV_OPA_COVER);
    lv_anim_set_duration(&in_anim, 200);
    lv_anim_set_exec_cb(&in_anim, anim_opa_cb);
    lv_anim_start(&in_anim);

    // Reset dwell start on reveal
    s_dwell_start_ms = millis();
}

void cycle_engine_tap() {
    Section* sec = library_store_get_active_section();
    if (!sec) {
        cycle_engine_next();
        return;
    }

    if (sec->reveal == REVEAL_TAP && s_current_snapshot.has_bottom && !s_bottom_revealed) {
        cycle_engine_reveal();
    } else {
        cycle_engine_next();
    }
}

void cycle_engine_preview_item(const char* item_id) {
    if (!item_id) return;
    portENTER_CRITICAL(&s_engine_notify_mux);
    snprintf(s_pending_preview_id, sizeof(s_pending_preview_id), "%s", item_id);
    s_pending_preview = true;
    portEXIT_CRITICAL(&s_engine_notify_mux);
}

void cycle_engine_notify_library_changed() {
    portENTER_CRITICAL(&s_engine_notify_mux);
    s_pending_library_changed = true;
    portEXIT_CRITICAL(&s_engine_notify_mux);
}

void cycle_engine_set_text_colors(uint32_t top_color_hex,
                                  uint32_t bottom_color_hex) {
    s_top_color = lv_color_hex(top_color_hex & 0xFFFFFFU);
    s_accent_color = lv_color_hex(bottom_color_hex & 0xFFFFFFU);
    if (s_top_label) {
        lv_obj_set_style_text_color(s_top_label, s_top_color, 0);
    }
    if (s_bottom_label) {
        lv_obj_set_style_text_color(s_bottom_label, s_accent_color, 0);
    }
    if (s_divider) lv_obj_set_style_bg_color(s_divider, ui_theme_surface_border(), 0);
    if (s_reveal_hint) {
        lv_obj_set_style_text_color(s_reveal_hint, ui_theme_text_secondary(), 0);
    }
    if (s_empty_hint) {
        lv_obj_set_style_text_color(s_empty_hint, ui_theme_text_secondary(), 0);
    }
}

void cycle_engine_set_global_transition(TransitionType transition) {
    if (transition != TRANSITION_CROSSFADE &&
        transition != TRANSITION_SLIDE && transition != TRANSITION_NONE) {
        transition = TRANSITION_CROSSFADE;
    }
    s_global_transition = transition;
}

void cycle_engine_set_paused(bool paused) {
    if (paused && !s_is_paused) s_pause_tick_ms = millis();
    s_is_paused = paused;
}

void cycle_engine_set_hud_visible(bool visible) {
    if (s_hud_visible_layout == visible) return;
    s_hud_visible_layout = visible;
    apply_card_layout();
}

bool cycle_engine_is_bottom_revealed() {
    return s_bottom_revealed;
}

bool cycle_engine_is_transitioning() {
    return s_is_transitioning;
}

bool cycle_engine_get_status(CycleEngineStatus* out_status) {
    if (!out_status) return false;
    memset(out_status, 0, sizeof(*out_status));
    const bool has_section = library_store_copy_active_section_name(
        out_status->section_name, sizeof(out_status->section_name));
    out_status->card_count = s_deck_size;
    out_status->card_position = s_deck_size > 0
        ? static_cast<uint16_t>(s_deck_pos + 1) : 0;
    out_status->has_hidden_answer =
        s_current_snapshot.has_bottom && !s_bottom_revealed;
    return has_section;
}
