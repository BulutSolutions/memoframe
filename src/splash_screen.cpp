#include "splash_screen.h"
#include "fonts.h"
#include "orientation_manager.h"
#include "ui_theme.h"
#include "ui_touch.h"
#include "version.h"
#include <Arduino.h>
#include <math.h>

namespace {

lv_obj_t* s_splash_root = nullptr;
lv_obj_t* s_logo_platter = nullptr;
lv_obj_t* s_left_wing = nullptr;
lv_obj_t* s_right_wing = nullptr;
lv_obj_t* s_diamond_core = nullptr;
lv_obj_t* s_crown_spark = nullptr;
lv_obj_t* s_progress_bar = nullptr;
lv_obj_t* s_status_label = nullptr;
lv_obj_t* s_title_label = nullptr;
lv_obj_t* s_sub_label = nullptr;
lv_obj_t* s_ver_label = nullptr;

constexpr uint32_t kSplashAutoContinueMs = 8000;  // after a power cut nobody may be there to tap

uint32_t s_anim_start_ms = 0;
volatile bool s_dismiss_requested = false;

static void splash_click_cb(lv_event_t*) {
    s_dismiss_requested = true;
}

static inline float ease_out_cubic(float t) {
    if (t <= 0.0f) return 0.0f;
    if (t >= 1.0f) return 1.0f;
    float f = t - 1.0f;
    return f * f * f + 1.0f;
}

static inline float ease_out_back(float t) {
    if (t <= 0.0f) return 0.0f;
    if (t >= 1.0f) return 1.0f;
    float c1 = 1.70158f;
    float c3 = c1 + 1.0f;
    float f = t - 1.0f;
    return 1.0f + c3 * f * f * f + c1 * f * f;
}

static inline float clamp01(float val) {
    if (val < 0.0f) return 0.0f;
    if (val > 1.0f) return 1.0f;
    return val;
}

static void splash_apply_anim(uint32_t elapsed) {
    if (!s_logo_platter) return;

    // 1. Platter aura (0ms -> 1000ms)
    float p_t = clamp01(static_cast<float>(elapsed) / 1000.0f);
    int32_t shadow_w = static_cast<int32_t>(p_t * 24.0f);
    uint8_t shadow_opa = static_cast<uint8_t>(p_t * 90.0f);
    lv_obj_set_style_shadow_width(s_logo_platter, shadow_w, 0);
    lv_obj_set_style_shadow_opa(s_logo_platter, shadow_opa, 0);

    // 2. Left Wing Slide (0ms -> 750ms)
    // Starts at x = -48, y = -22, rot = -200 (-20 deg), opa = 0
    // Ends at x = -18, y = 2, rot = 0, opa = 255
    if (s_left_wing) {
        float lw_t = clamp01(static_cast<float>(elapsed) / 750.0f);
        float lw_prog = ease_out_cubic(lw_t);
        int32_t lw_x = static_cast<int32_t>(-48.0f + lw_prog * 30.0f);
        int32_t lw_y = static_cast<int32_t>(-22.0f + lw_prog * 24.0f);
        int32_t lw_rot = static_cast<int32_t>(-200.0f + lw_prog * 200.0f);
        uint8_t lw_opa = static_cast<uint8_t>(lw_t * 255.0f);

        lv_obj_align(s_left_wing, LV_ALIGN_CENTER, lw_x, lw_y);
        lv_obj_set_style_transform_rotation(s_left_wing, lw_rot, 0);
        lv_obj_set_style_opa(s_left_wing, lw_opa, 0);
    }

    // 3. Right Wing Slide (80ms -> 830ms)
    // Starts at x = 48, y = -22, rot = 200 (+20 deg), opa = 0
    // Ends at x = 18, y = 2, rot = 0, opa = 255
    if (s_right_wing) {
        float rw_t = clamp01(static_cast<float>((int32_t)elapsed - 80) / 750.0f);
        float rw_prog = ease_out_cubic(rw_t);
        int32_t rw_x = static_cast<int32_t>(48.0f - rw_prog * 30.0f);
        int32_t rw_y = static_cast<int32_t>(-22.0f + rw_prog * 24.0f);
        int32_t rw_rot = static_cast<int32_t>(200.0f - rw_prog * 200.0f);
        uint8_t rw_opa = static_cast<uint8_t>(rw_t * 255.0f);

        lv_obj_align(s_right_wing, LV_ALIGN_CENTER, rw_x, rw_y);
        lv_obj_set_style_transform_rotation(s_right_wing, rw_rot, 0);
        lv_obj_set_style_opa(s_right_wing, rw_opa, 0);
    }

    // 4. Center Diamond Core (350ms -> 1000ms)
    // Expands with bounce from scale 0 -> 256 (overshoots slightly up to ~320, settles at 256 = 1.0x)
    // Rotated 450 (45 degrees) always
    if (s_diamond_core) {
        float dc_t = clamp01(static_cast<float>((int32_t)elapsed - 350) / 650.0f);
        float dc_prog = ease_out_back(dc_t);
        if (dc_prog < 0.0f) dc_prog = 0.0f;
        int32_t dc_scale = static_cast<int32_t>(dc_prog * 256.0f);
        uint8_t dc_opa = static_cast<uint8_t>(clamp01(dc_t * 2.0f) * 255.0f);

        lv_obj_align(s_diamond_core, LV_ALIGN_CENTER, 0, 6);
        lv_obj_set_style_transform_rotation(s_diamond_core, 450, 0);
        lv_obj_set_style_transform_scale(s_diamond_core, dc_scale, 0);
        lv_obj_set_style_opa(s_diamond_core, dc_opa, 0);
    }

    // 5. Crown Spark (600ms -> 1100ms)
    // Pops in at the top apex of diamond (x = 0, y = -8)
    if (s_crown_spark) {
        float cs_t = clamp01(static_cast<float>((int32_t)elapsed - 600) / 500.0f);
        float cs_prog = ease_out_back(cs_t);
        if (cs_prog < 0.0f) cs_prog = 0.0f;
        int32_t cs_scale = static_cast<int32_t>(cs_prog * 256.0f);
        uint8_t cs_opa = static_cast<uint8_t>(clamp01(cs_t * 2.5f) * 255.0f);

        lv_obj_align(s_crown_spark, LV_ALIGN_CENTER, 0, -8);
        lv_obj_set_style_transform_scale(s_crown_spark, cs_scale, 0);
        lv_obj_set_style_opa(s_crown_spark, cs_opa, 0);
    }
}

static void splash_apply_cyclic_anim(uint32_t t_ms) {
    if (!s_logo_platter) return;

    const uint32_t ASSEMBLE_DUR = 1100;
    const uint32_t HOLD_DUR = 1600;
    const uint32_t RETRACT_DUR = 600;
    const uint32_t PAUSE_DUR = 300;
    const uint32_t CYCLE_PERIOD = ASSEMBLE_DUR + HOLD_DUR + RETRACT_DUR + PAUSE_DUR;  // 3600ms total

    const uint32_t phase_t = t_ms % CYCLE_PERIOD;

    if (phase_t <= ASSEMBLE_DUR) {
        // Phase 1: Reveal & Assembly (0ms -> 1100ms)
        splash_apply_anim(phase_t);
    } else if (phase_t <= ASSEMBLE_DUR + HOLD_DUR) {
        // Phase 2: Grand Hold (1100ms -> 2700ms, 1.6 seconds in full glory)
        splash_apply_anim(ASSEMBLE_DUR);
    } else if (phase_t <= ASSEMBLE_DUR + HOLD_DUR + RETRACT_DUR) {
        // Phase 3: Elegant Retract & Fold (2700ms -> 3300ms, 0.6 seconds)
        float r_t = clamp01(static_cast<float>(phase_t - (ASSEMBLE_DUR + HOLD_DUR)) / static_cast<float>(RETRACT_DUR));
        float r_prog = ease_out_cubic(r_t);

        // Retract Left Wing: -18 -> -48, rot 0 -> -200, opa 255 -> 0
        if (s_left_wing) {
            int32_t lw_x = static_cast<int32_t>(-18.0f - r_prog * 30.0f);
            int32_t lw_y = static_cast<int32_t>(2.0f - r_prog * 24.0f);
            int32_t lw_rot = static_cast<int32_t>(-r_prog * 200.0f);
            uint8_t lw_opa = static_cast<uint8_t>((1.0f - r_prog) * 255.0f);

            lv_obj_align(s_left_wing, LV_ALIGN_CENTER, lw_x, lw_y);
            lv_obj_set_style_transform_rotation(s_left_wing, lw_rot, 0);
            lv_obj_set_style_opa(s_left_wing, lw_opa, 0);
        }

        // Retract Right Wing: 18 -> 48, rot 0 -> 200, opa 255 -> 0
        if (s_right_wing) {
            int32_t rw_x = static_cast<int32_t>(18.0f + r_prog * 30.0f);
            int32_t rw_y = static_cast<int32_t>(2.0f - r_prog * 24.0f);
            int32_t rw_rot = static_cast<int32_t>(r_prog * 200.0f);
            uint8_t rw_opa = static_cast<uint8_t>((1.0f - r_prog) * 255.0f);

            lv_obj_align(s_right_wing, LV_ALIGN_CENTER, rw_x, rw_y);
            lv_obj_set_style_transform_rotation(s_right_wing, rw_rot, 0);
            lv_obj_set_style_opa(s_right_wing, rw_opa, 0);
        }

        // Retract Diamond Core: scale 256 -> 0, opa 255 -> 0
        if (s_diamond_core) {
            int32_t dc_scale = static_cast<int32_t>((1.0f - r_prog) * 256.0f);
            uint8_t dc_opa = static_cast<uint8_t>((1.0f - r_prog) * 255.0f);

            lv_obj_set_style_transform_scale(s_diamond_core, dc_scale, 0);
            lv_obj_set_style_opa(s_diamond_core, dc_opa, 0);
        }

        // Retract Crown Spark: scale 256 -> 0, opa 255 -> 0
        if (s_crown_spark) {
            int32_t cs_scale = static_cast<int32_t>((1.0f - r_prog) * 256.0f);
            uint8_t cs_opa = static_cast<uint8_t>((1.0f - r_prog) * 255.0f);

            lv_obj_set_style_transform_scale(s_crown_spark, cs_scale, 0);
            lv_obj_set_style_opa(s_crown_spark, cs_opa, 0);
        }

        // Retract Platter Aura
        int32_t shadow_w = static_cast<int32_t>((1.0f - r_prog) * 24.0f);
        uint8_t shadow_opa = static_cast<uint8_t>((1.0f - r_prog) * 90.0f);
        lv_obj_set_style_shadow_width(s_logo_platter, shadow_w, 0);
        lv_obj_set_style_shadow_opa(s_logo_platter, shadow_opa, 0);
    } else {
        // Phase 4: Calm Inhale (3300ms -> 3600ms, 0.3 seconds reset)
        splash_apply_anim(0);
    }
}

}  // namespace

void splash_screen_show() {
    if (s_splash_root) return;

    s_anim_start_ms = millis();

    // Create on lv_layer_top() so it remains strictly on top of all screens & widgets
    s_splash_root = lv_obj_create(lv_layer_top());
    lv_obj_set_size(s_splash_root, 480, 480);
    lv_obj_align(s_splash_root, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(s_splash_root, lv_color_hex(amoled::COLOR_CANVAS), 0);
    lv_obj_set_style_bg_opa(s_splash_root, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_splash_root, 0, 0);
    lv_obj_set_style_pad_all(s_splash_root, 0, 0);
    lv_obj_remove_flag(s_splash_root, LV_OBJ_FLAG_SCROLLABLE);

    // 1. Hero Platter (Emerald glow + rounded square badge)
    s_logo_platter = lv_obj_create(s_splash_root);
    lv_obj_set_size(s_logo_platter, 104, 104);
    lv_obj_align(s_logo_platter, LV_ALIGN_CENTER, 0, -68);
    lv_obj_set_style_bg_color(s_logo_platter, lv_color_hex(0x0A121A), 0);
    lv_obj_set_style_bg_opa(s_logo_platter, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(s_logo_platter, 28, 0);
    lv_obj_set_style_border_color(s_logo_platter, lv_color_hex(0x10B981), 0);
    lv_obj_set_style_border_width(s_logo_platter, 2, 0);
    lv_obj_set_style_shadow_color(s_logo_platter, lv_color_hex(0x10B981), 0);
    lv_obj_set_style_shadow_width(s_logo_platter, 0, 0);
    lv_obj_set_style_shadow_spread(s_logo_platter, 2, 0);
    lv_obj_set_style_shadow_opa(s_logo_platter, 0, 0);
    lv_obj_set_style_pad_all(s_logo_platter, 0, 0);
    lv_obj_remove_flag(s_logo_platter, LV_OBJ_FLAG_SCROLLABLE);

    // Left Wing (Architectural folded slate)
    s_left_wing = lv_obj_create(s_logo_platter);
    lv_obj_set_size(s_left_wing, 16, 36);
    lv_obj_set_style_bg_color(s_left_wing, lv_color_hex(0x132433), 0);
    lv_obj_set_style_bg_opa(s_left_wing, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(s_left_wing, 4, 0);
    lv_obj_set_style_border_color(s_left_wing, lv_color_hex(0x25425C), 0);
    lv_obj_set_style_border_width(s_left_wing, 1, 0);
    lv_obj_set_style_pad_all(s_left_wing, 0, 0);
    lv_obj_set_style_transform_pivot_x(s_left_wing, 8, 0);
    lv_obj_set_style_transform_pivot_y(s_left_wing, 18, 0);
    lv_obj_remove_flag(s_left_wing, LV_OBJ_FLAG_SCROLLABLE);

    // Right Wing (Crisp glowing emerald slate)
    s_right_wing = lv_obj_create(s_logo_platter);
    lv_obj_set_size(s_right_wing, 16, 36);
    lv_obj_set_style_bg_color(s_right_wing, lv_color_hex(0x0E212E), 0);
    lv_obj_set_style_bg_opa(s_right_wing, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(s_right_wing, 4, 0);
    lv_obj_set_style_border_color(s_right_wing, lv_color_hex(0x10B981), 0);
    lv_obj_set_style_border_width(s_right_wing, 2, 0);
    lv_obj_set_style_pad_all(s_right_wing, 0, 0);
    lv_obj_set_style_transform_pivot_x(s_right_wing, 8, 0);
    lv_obj_set_style_transform_pivot_y(s_right_wing, 18, 0);
    lv_obj_remove_flag(s_right_wing, LV_OBJ_FLAG_SCROLLABLE);

    // Center Diamond Core (Rotated 45 degrees, emerald prism core)
    s_diamond_core = lv_obj_create(s_logo_platter);
    lv_obj_set_size(s_diamond_core, 18, 18);
    lv_obj_set_style_bg_color(s_diamond_core, lv_color_hex(0x10B981), 0);
    lv_obj_set_style_bg_opa(s_diamond_core, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(s_diamond_core, 3, 0);
    lv_obj_set_style_border_width(s_diamond_core, 0, 0);
    lv_obj_set_style_pad_all(s_diamond_core, 0, 0);
    lv_obj_set_style_transform_pivot_x(s_diamond_core, 9, 0);
    lv_obj_set_style_transform_pivot_y(s_diamond_core, 9, 0);
    lv_obj_remove_flag(s_diamond_core, LV_OBJ_FLAG_SCROLLABLE);

    // Crown Spark (White apex focal spark)
    s_crown_spark = lv_obj_create(s_logo_platter);
    lv_obj_set_size(s_crown_spark, 6, 6);
    lv_obj_set_style_bg_color(s_crown_spark, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_bg_opa(s_crown_spark, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(s_crown_spark, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(s_crown_spark, 0, 0);
    lv_obj_set_style_pad_all(s_crown_spark, 0, 0);
    lv_obj_set_style_transform_pivot_x(s_crown_spark, 3, 0);
    lv_obj_set_style_transform_pivot_y(s_crown_spark, 3, 0);
    lv_obj_remove_flag(s_crown_spark, LV_OBJ_FLAG_SCROLLABLE);

    // 2. Main Title (Audiowide)
    s_title_label = lv_label_create(s_splash_root);
    lv_label_set_text(s_title_label, "MEMOFRAME");
    const lv_font_t* title_font = font_get_title(30);
    if (title_font) lv_obj_set_style_text_font(s_title_label, title_font, 0);
    lv_obj_set_style_text_color(s_title_label, lv_color_hex(amoled::COLOR_TEXT_PRIMARY), 0);
    lv_obj_align(s_title_label, LV_ALIGN_CENTER, 0, 24);

    // 3. Subtitle / Tagline
    s_sub_label = lv_label_create(s_splash_root);
    lv_label_set_text(s_sub_label, "SMART CARDS & NOTES");
    const lv_font_t* sub_font = font_get(13);
    if (sub_font) lv_obj_set_style_text_font(s_sub_label, sub_font, 0);
    lv_obj_set_style_text_color(s_sub_label, lv_color_hex(0x10B981), 0);
    lv_obj_set_style_text_letter_space(s_sub_label, 3, 0);
    lv_obj_align(s_sub_label, LV_ALIGN_CENTER, 0, 54);

    // 4. Sleek Progress Bar
    s_progress_bar = lv_bar_create(s_splash_root);
    lv_obj_set_size(s_progress_bar, 180, 4);
    lv_obj_align(s_progress_bar, LV_ALIGN_CENTER, 0, 108);
    lv_obj_set_style_bg_color(s_progress_bar, lv_color_hex(0x1C2430), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(s_progress_bar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(s_progress_bar, 2, LV_PART_MAIN);
    lv_obj_set_style_bg_color(s_progress_bar, lv_color_hex(0x10B981), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(s_progress_bar, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_radius(s_progress_bar, 2, LV_PART_INDICATOR);
    lv_bar_set_value(s_progress_bar, 10, LV_ANIM_OFF);

    // 5. Status Label
    s_status_label = lv_label_create(s_splash_root);
    lv_label_set_text(s_status_label, "Loading library...");
    const lv_font_t* status_font = font_get(12);
    if (status_font) lv_obj_set_style_text_font(s_status_label, status_font, 0);
    lv_obj_set_style_text_color(s_status_label, lv_color_hex(amoled::COLOR_TEXT_MUTED), 0);
    lv_obj_align(s_status_label, LV_ALIGN_CENTER, 0, 130);

    // 6. Version Footer
    s_ver_label = lv_label_create(s_splash_root);
    char ver_buf[32];
    snprintf(ver_buf, sizeof(ver_buf), "v%s", FIRMWARE_VERSION_STRING);
    lv_label_set_text(s_ver_label, ver_buf);
    const lv_font_t* ver_font = font_get(14);
    if (ver_font) lv_obj_set_style_text_font(s_ver_label, ver_font, 0);
    lv_obj_set_style_text_color(s_ver_label, lv_color_hex(amoled::COLOR_TEXT_MUTED), 0);
    lv_obj_align(s_ver_label, LV_ALIGN_BOTTOM_MID, 0, -26);

    // Initialize elements at t=0
    splash_apply_anim(0);

    // Ensure splash root is on the very top of all display layers
    lv_obj_move_to_index(s_splash_root, -1);
    lv_timer_handler();
}

void splash_screen_update(const char* status, int progress) {
    if (!s_splash_root) return;

    lv_obj_move_foreground(s_splash_root);

    if (s_status_label && status && status[0]) {
        lv_label_set_text(s_status_label, status);
        lv_obj_align(s_status_label, LV_ALIGN_CENTER, 0, 130);
    }
    if (s_progress_bar && progress >= 0) {
        if (progress > 100) progress = 100;
        lv_bar_set_value(s_progress_bar, progress, LV_ANIM_OFF);
    }

    lv_timer_handler();
}

void splash_screen_finish(bool wait_for_tap, uint32_t hold_ms) {
    if (!s_splash_root) return;

    lv_obj_move_foreground(s_splash_root);

    // Complete progress bar to 100% and indicate ready
    if (s_progress_bar) {
        lv_bar_set_value(s_progress_bar, 100, LV_ANIM_OFF);
    }

    if (wait_for_tap) {
        // Switch status label to a readable emerald tap prompt (16 px, accent)
        if (s_status_label) {
            lv_label_set_text(s_status_label, "TAP ANYWHERE TO START");
            const lv_font_t* prompt_font = font_get(16);
            if (prompt_font) lv_obj_set_style_text_font(s_status_label, prompt_font, 0);
            lv_obj_set_style_text_color(s_status_label, lv_color_hex(amoled::COLOR_ACCENT_PRIMARY), 0);
            lv_obj_set_style_text_letter_space(s_status_label, 1, 0);
            lv_obj_align(s_status_label, LV_ALIGN_CENTER, 0, 130);
        }
        lv_obj_move_foreground(s_splash_root);
        lv_timer_handler();

        // 1. Drain active touches: Screen MUST be fully released for at least 250ms
        // before we accept any dismiss tap.
        uint32_t release_time = millis();
        while (millis() - release_time < 250) {
            orientation_tick();
            lv_timer_handler();
            if (ui_touch_is_pressed()) {
                release_time = millis();
            }
            delay(15);
        }

        // 2. Setup touch dismiss callback
        s_dismiss_requested = false;
        lv_obj_add_flag(s_splash_root, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(s_splash_root, splash_click_cb, LV_EVENT_CLICKED, nullptr);

        // 3. Repeating live animation loop:
        // Assembles -> Holds proudly (1.6s) -> Folds back smoothly -> Repeats!
        // Stays alive and breathing until the user taps, at most kSplashAutoContinueMs.
        const uint32_t anim_loop_start = millis();
        while (!s_dismiss_requested) {
            const uint32_t elapsed = millis() - anim_loop_start;
            if (elapsed >= kSplashAutoContinueMs) break;

            // Drive repeating Monogram 'M' Prism animation cycle
            splash_apply_cyclic_anim(elapsed);

            // Status label breathing pulse
            const float phase = static_cast<float>(elapsed % 2000) / 2000.0f;
            const uint8_t pulse_opa = static_cast<uint8_t>(180.0f + 75.0f * (0.5f + 0.5f * sinf(phase * 6.283185f)));
            if (s_status_label) {
                lv_obj_set_style_text_opa(s_status_label, pulse_opa, 0);
            }

            orientation_tick();
            lv_timer_handler();

            if (ui_touch_is_pressed()) {
                s_dismiss_requested = true;
                break;
            }
            delay(15);
        }

        // Lock to 100% assembled state for clean dismissal
        splash_apply_anim(1100);
        if (s_status_label) {
            lv_obj_set_style_text_opa(s_status_label, LV_OPA_COVER, 0);
        }
        lv_timer_handler();

        // Wait for touch release so dismiss tap does not propagate into cards/HUD
        while (ui_touch_is_pressed()) {
            orientation_tick();
            lv_timer_handler();
            delay(15);
        }
    } else {
        // Single cycle if not waiting for tap
        const uint32_t anim_start = millis();
        while (millis() - anim_start < 1200) {
            uint32_t elapsed = millis() - anim_start;
            splash_apply_anim(elapsed);
            orientation_tick();
            lv_timer_handler();
            delay(15);
        }
        splash_apply_anim(1200);
        lv_timer_handler();
        delay(hold_ms);
    }

    // Instant zero-lag transition: immediately delete splash root
    if (s_splash_root) {
        lv_obj_delete(s_splash_root);
        s_splash_root = nullptr;
        s_logo_platter = nullptr;
        s_left_wing = nullptr;
        s_right_wing = nullptr;
        s_diamond_core = nullptr;
        s_crown_spark = nullptr;
        s_progress_bar = nullptr;
        s_status_label = nullptr;
        s_title_label = nullptr;
        s_sub_label = nullptr;
        s_ver_label = nullptr;
        lv_timer_handler();
    }
}

bool splash_screen_is_active() {
    return s_splash_root != nullptr;
}
