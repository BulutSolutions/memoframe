#!/usr/bin/env python3
"""Static integration checks for MemoFrame reliability features."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def source(path: str) -> str:
    return (ROOT / path).read_text(encoding="utf-8")


def require(value: bool, message: str) -> None:
    if not value:
        raise AssertionError(message)


def main() -> int:
    main_cpp = source("src/main.cpp")
    orientation = source("src/orientation_manager.cpp")
    cycle = source("src/cycle_engine.cpp")
    store = source("src/library_store.cpp")
    web = source("src/web_server.cpp")
    reset = source("src/factory_reset.cpp")
    status = source("src/ui_status.cpp")
    touch = source("src/ui_touch.cpp")
    menu = source("src/ui_settings.cpp")
    theme = source("src/ui_theme.h") + source("src/ui_theme.cpp")
    text_fit = source("src/text_fit.cpp")
    wifi = source("src/wifi_manager.cpp")
    wifi_header = source("src/wifi_manager.h")
    web_server = source("src/web_server.cpp")
    menu_cpp = source("src/ui_settings.cpp")
    font_build = source("tools/build_font.sh")

    for token in (
        "battery_manager_init();",
        "battery_manager_tick();",
        'hande_time_begin();',
        "hande_time_loop();",
        "hande_system_menu_init(config);",
        "hande_system_menu_tick();",
        "config.factory_reset = memoframe_factory_reset;",
        'splash_screen_show();',
    ):
        require(token in main_cpp, f"missing runtime integration: {token}")

    require("cycle_engine_is_transitioning()" in orientation,
            "rotation can commit during animation")
    require("anim_slide_out_ready_cb" in cycle and
            "anim_slide_in_ready_cb" in cycle,
            "slide is not a real two-phase animation")
    require("s_deck[0] == previous_last" in cycle,
            "shuffle boundary repeat guard missing")
    require("persist_or_restore()" in store and
            "RAM restored from last committed library" in store,
            "failed mutations do not restore committed state")
    require("Invalid live library; preserving backup" in store,
            "live JSON validity does not protect backup")
    require("library_store_add_items_batch" in store,
            "bulk import still persists once per card")
    require("library_store_export_stream" in store and
            "library_store_export_json" not in store,
            "export still builds a whole-library JsonDocument")
    require("setContentLength(CONTENT_LENGTH_UNKNOWN)" in web and
            "class ChunkedPrint" in web,
            "export is not streamed as HTTP chunks")
    require(web.index("void handle_export()") < web.index("s_server.sendContent(\"\");")
            if "void handle_export()" in web else False,
            "chunked export never sends its terminating chunk")
    require("require_allowed_host()" in
            web[web.index("void handle_export()"):
                web.index("void handle_export()") + 600],
            "export leaks the whole library without an authority check")
    require("library_store_set_items_enabled" in store and
            '"/api/items/enabled"' in web,
            "bulk pause/enable is not a single persisted operation")
    require("for (const id of selectedIds)" not in web,
            "bulk pause still sends one previewing request per card")
    require("preview && enabled" in web and
            "cycle_engine_notify_library_changed();" in web,
            "ordinary enable/pause updates can still preview disabled cards")
    require("const bool kept_current = rebuild_deck(true)" in cycle and
            "if (!kept_current) load_item_at_cursor();" in cycle,
            "bulk library changes do not preserve the current active card")
    require("cancel_container_transition();" in cycle and
            "lv_anim_delete(s_container, anim_opa_cb)" in cycle and
            "lv_anim_delete(s_container, anim_x_cb)" in cycle,
            "replacement renders do not coalesce stale display animations")
    require("No active cards." in cycle and
            "s_rendered_item_idx = UINT16_MAX" in cycle,
            "zero-enabled-card rebuild can leave a paused card visible")
    require("update_empty_hint" in cycle and
            "library_store_copy_active_section_name" in cycle and
            'No active cards\\nin \\"%.48s\\"' in cycle,
            "empty state does not identify the active deck")
    require("had_visible_card" in cycle and
            "? s_global_transition : TRANSITION_NONE" in cycle,
            "pause-all does not transition smoothly to the empty state")
    require("s_slide_direction = slide_direction < 0 ? -1 : 1" in cycle and
            "load_item_at_cursor(1)" in cycle and
            "load_item_at_cursor(-1)" in cycle and
            "incoming_start = s_slide_direction > 0" in cycle and
            "outgoing_end = s_slide_direction > 0" in cycle,
            "slide transitions do not follow navigation direction")

    require('s_server.header("Origin")' in web,
            "Origin is not validated")
    for forbidden in ('host.startsWith("192.168.")',
                      'host.startsWith("10.")',
                      'host.startsWith("172.")',
                      "host.isEmpty()"):
        require(forbidden not in web, f"permissive host rule remains: {forbidden}")
    require('s_server.collectHeaders(collected_headers, 1)' in web,
            "Origin header is not collected")
    require('id="busyOverlay"' in web and "updateBusy(" in web,
            "web import progress UI missing")
    require('value="slide"' in web,
            "slide transition is not exposed on the web")

    require('"mf_display"' in reset and 'preferences.clear()' in reset,
            "factory reset does not clear MemoFrame settings")
    require(all(name in reset for name in ("mf_networks", "mf_rotate", "mf_time")) and "WiFi.disconnect" not in reset,
            "factory reset must only touch private app storage")
    require("battery_manager_snapshot()" in status,
            "battery state is not shown on-device")
    require("ui_status_handle_tap" in touch and
            "cycle_engine_tap();" not in touch,
            "single tap still changes content instead of revealing the HUD")
    require("launcher_bridge_return" not in touch,
            "hidden two-finger Launcher shortcut remains")
    require("has_hidden_answer" in status and "cycle_engine_tap()" in status,
            "hidden answer does not trigger direct tap reveal")
    require("CLOCK_X" in status and "DATE_X" in status and "BATTERY_X" in status,
            "Single-row HUD top bar layout tokens missing")
    require("UI_CORNER_TEXT_INSET" in status,
            "rounded-corner safe-area tokens are not applied")
    require(not (ROOT / "src/ui_menu.cpp").exists(),
            "the old MemoFrame device menu overlay is still built")
    require("hande_settings_gear_create(parent, ui_settings_open)" in status and
            "set_hidden(s_gear, !s_hud_visible)" in status,
            "the Settings gear is not shown with the HUD")
    require("hande_settings_is_open()" in touch and
            "ui_settings_open();" in touch,
            "card gestures act under Settings, or swipe down does not open it")
    require("hande_settings_open(config)" in menu and
            "cycle_engine_set_paused(true)" in menu and
            "cycle_engine_set_paused(false)" in menu,
            "Settings does not pause and resume the cards")
    require("lv_obj_set_style_shadow_width(button, 0" in theme,
            "button shadow suppression is missing")
    for forbidden in ("lv_palette_main", "0x161618", "0x242428",
                      "0x3B2828", "LV_PALETTE_GREY"):
        require(forbidden not in menu + status,
                f"gray/synthetic-surface device styling remains: {forbidden}")
    require("kVerticalSafetyPx" in text_fit and
            text_fit.count("line_space_for_font") >= 3,
            "text measurement/render spacing can diverge or clip descenders")
    require("text_marquee_apply" in text_fit and
            "LV_LABEL_LONG_SCROLL_CIRCULAR" in text_fit,
            "fixed-size circular marquee renderer is missing")
    require("MARQUEE_FONT_PX = 52" in cycle and
            "MARQUEE_W = 368" in cycle and
            "kEdgeGapChars = 2" in text_fit,
            "top and bottom text do not share the round-screen-safe marquee")
    require("text_fit_apply(" not in cycle,
            "adaptive wrapping still overrides the marquee on card renders")
    require("MARQUEE_DWELL_PAD_MS" in cycle,
            "long cards can advance before one marquee cycle completes")
    require("U+00A0-017F" in font_build and "tools/embed_font.py" in font_build,
            "font subset can regress Turkish extended glyph coverage")

    require("WiFi.mode(WIFI_OFF)" in wifi and
            "wifi_web_open" in wifi and
            "start_hotspot" in wifi and
            "WIFI_STORAGE_RAM" in wifi,
            "Web Manager does not have a radio-off LAN/hotspot fallback")
    require("kWebIdleTimeoutMs" in wifi and
            "kWebMaximumSessionMs" in wifi and
            "wifi_web_note_activity" in wifi_header,
            "Web Manager session lacks bounded inactivity shutdown")
    require("web_server_stop" in web_server and
            '"/api/web/activity"' in web_server and
            "noteWebActivity" in web_server,
            "Web Manager activity cannot safely stop the radio")
    require("wifi_web_open()" in menu_cpp and
            "wifi_web_close()" in menu_cpp and
            'hande_row_toggle("Web Manager"' in menu_cpp and
            "hande_row_custom(" in menu_cpp and
            "lv_qrcode_update" in menu_cpp and
            "Open  http://%s" in menu_cpp,
            "Settings does not expose Web Manager control, QR and address")
    require("lv_screen_load" not in menu_cpp and
            "lv_obj_create(nullptr)" not in menu_cpp,
            "MemoFrame builds its own settings screen instead of the shared one")
    require("wifi_web_get_qr_payload" in wifi_header and
            "WIFI:T:WPA;S:%s;P:%s;;" in wifi and
            "LV_USE_QRCODE" in source("platformio.ini"),
            "Web Manager QR flow is not available for LAN and hotspot modes")
    require("launcher_bridge_return" not in menu_cpp and
            "factory_reset_begin()" not in menu_cpp,
            "system actions leaked into the normal settings hub")
    loop_body = main_cpp[main_cpp.index("void loop()"):]
    require(loop_body.index("hande_system_menu_tick();") <
            loop_body.index("lv_timer_handler();"),
            "System Menu must tick before lv_timer_handler()")
    require("hande_system_menu_active()" in touch,
            "app gestures still act while the System Menu is up")
    require("bool memoframe_factory_reset()" in reset and
            "LittleFS.format" not in reset,
            "factory reset hook missing or formats the shared LittleFS")
    require(not (ROOT / "src/system_menu.cpp").exists(),
            "the old MemoFrame system menu is still built")

    standalone_partitions = source("partitions/standalone_16MB.csv")
    layout = {row.split(",")[0].strip(): [int(value, 0) for value in row.split(",")[3:5]]
              for row in standalone_partitions.splitlines() if row and not row.startswith("#")}
    require(layout["app0"] == [0x10000, 0x400000], "unexpected app partition")
    require(layout["spiffs"] == [0xc90000, 0x360000], "unexpected filesystem partition")
    require("wifi_edit_network(" in web and '"/api/network"' in web and
            "wifi_web_mode() != WifiWebMode::HOTSPOT" in wifi,
            "network management must require the local hotspot")
    require("s_server.authenticate(" in web and "wifi_session_code()" in web,
            "missing LAN session authentication")
    require("take_reset_request()" in main_cpp and "hande_system_menu_open_reset()" in main_cpp,
            "remote reset must ask on the device")
    require("library_partition_blank()" in store and "LittleFS.begin(true)" not in store,
            "only erased flash can be auto-formatted")

    print("PASS MemoFrame reliability integration contract")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
