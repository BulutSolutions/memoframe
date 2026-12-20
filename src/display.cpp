#include "display.h"
#include "settings_store.h"

#include "hande_display.h"

// MemoFrame's display names over the shared display driver (src/hande_display.cpp):
// 480x480, one 40-line strip in internal DMA SRAM, synchronous flush, software rotation.

static bool s_display_sleeping = false;

bool display_init()
{
    HandeDisplayConfig config;
    return hande_display_init(config);
}

lv_display_t* display_get_disp()
{
    return hande_display_get();
}

void display_set_brightness(uint8_t brightness)
{
    hande_display_set_brightness(s_display_sleeping ? 0 : brightness);
}

void display_set_sleep(bool sleep)
{
    if (!hande_display_gfx()) {
        s_display_sleeping = sleep;
        return;
    }

    if (sleep) {
        hande_display_panel_off();
        hande_display_set_brightness(0);
        s_display_sleeping = true;
    } else {
        hande_display_panel_on();
        hande_display_set_brightness(settings_store_snapshot().brightness);
        s_display_sleeping = false;
    }
}

bool display_is_sleeping()
{
    return s_display_sleeping;
}

void display_set_orientation(uint8_t orientation)
{
    hande_display_set_orientation(orientation);
}

uint8_t display_get_orientation()
{
    return hande_display_get_orientation();
}
