#pragma once

// MemoFrame's rows on the shared Settings screen (src/hande_settings.cpp).
// Opened by the gear in the HUD (ui_status) or a swipe down. LVGL thread only.

#include <stdint.h>

void ui_settings_open();
// True once after a setting changed the panel brightness outside the display policy (slider preview or a save):
// the policy must re-apply its own value.
bool ui_settings_take_display_dirty();
