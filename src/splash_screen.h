#pragma once

#include <lvgl.h>
#include <stdint.h>

/**
 * @brief Displays the AMOLED-optimized MemoFrame splash screen.
 * Follows pure-black (0x000000) canvas, emerald glowing card stack emblem,
 * high-contrast typography, and live loading progress indicator.
 */
void splash_screen_show();

/**
 * @brief Updates the splash screen status label and progress bar.
 * @param status Status message to display below the progress bar.
 * @param progress Value between 0 and 100 (-1 to leave unchanged).
 */
void splash_screen_update(const char* status, int progress = -1);

/**
 * @brief Finishes loading and holds the splash screen on screen until the user taps to dismiss.
 * Allows indefinite inspection so the user can examine the visual design at their leisure.
 * @param wait_for_tap If true, holds indefinitely until a screen tap (with gentle prompt pulse).
 *                     If false, holds for hold_ms then fades out.
 * @param hold_ms Minimum duration in milliseconds to hold.
 */
void splash_screen_finish(bool wait_for_tap = true, uint32_t hold_ms = 600);

/**
 * @brief Returns true while the splash screen is visible on screen.
 */
bool splash_screen_is_active();
