#!/usr/bin/env python3
"""Host checks for MemoFrame's web-first settings boundary."""

from __future__ import annotations

import re
import subprocess
import tempfile
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def main() -> int:
    with tempfile.TemporaryDirectory(prefix="memoframe-settings-") as temp:
        binary = Path(temp) / "policy"
        subprocess.run(
            [
                "c++",
                "-std=c++17",
                "-Wall",
                "-Wextra",
                "-Werror",
                "-Isrc",
                "tools/display_settings_policy_harness.cpp",
                "-o",
                str(binary),
            ],
            cwd=ROOT,
            check=True,
        )
        subprocess.run([str(binary)], check=True)

        web = (ROOT / "src/web_server.cpp").read_text(encoding="utf-8")
        settings_ui = (ROOT / "src/ui_settings.cpp").read_text(encoding="utf-8")
        main_source = (ROOT / "src/main.cpp").read_text(encoding="utf-8")
        required_web_tokens = (
            '"/api/display-settings"',
            '"/api/system/time"',
            'id="setBrightness"',
            'id="setTopColorHex"',
            'id="setBottomColorHex"',
            'class="hex-input memoframe-color-input"',
            'data-coloris',
            'href="/coloris.min.css"',
            'src="/coloris.min.js"',
            'Coloris({',
            'swatches:',
            'scheduleDisplaySync(125)',
            'scheduleDeckSync(0)',
            'id="setIdleHours"',
            'screen_off_idle_hours',
            'updateIdleHoursLabel',
            'updateIdleControls',
            'top_color:',
            'bottom_color:',
            'id="setTransition"',
            'id="setNightDim"',
            'id="setHudAutoHide"',
            'id="setIdleOff"',
            'hud_auto_hide:',
            "if (!res.ok) throw new Error('Save failed')",
            "library_store_update_active_section_settings",
            "settings_store_update(settings)",
            'url(\'/material-symbols.ttf\')',
            's_server.on("/material-symbols.ttf"',
            "kMaterialSymbolsFont",
            's_server.on("/coloris.min.css"',
            's_server.on("/coloris.min.js"',
            "kColorisCss",
            "kColorisJs",
            '"no-store, no-cache, must-revalidate, max-age=0"',
        )
        for token in required_web_tokens:
            require(token in web, f"missing web settings contract: {token}")

        for external_font_host in ("fonts.googleapis.com", "fonts.gstatic.com"):
            require(external_font_host not in web,
                    f"web icons still depend on {external_font_host}")
        for ux_antipattern in ("user-scalable=no", "maximum-scale=1",
                               '<div class="tab-btn"', "transition: all"):
            require(ux_antipattern not in web,
                    f"web UX anti-pattern remains: {ux_antipattern}")
        for ux_contract in ('role="tablist"', 'aria-live="polite"',
                            'prefers-reduced-motion', 'content-visibility:auto',
                            'class="skip-link"'):
            require(ux_contract in web,
                    f"missing web UX contract: {ux_contract}")
        for batch_contract in ('id="batchEnableBtn"',
                               'id="batchPauseBtn"',
                               "enableBtn.hidden = count === 0 || pausedCount === 0",
                               "pauseBtn.hidden = count === 0 || enabledCount === 0",
                               "selectAll.indeterminate",
                               "batchOperationInFlight",
                               "setBatchBusy(true)"):
            require(batch_contract in web,
                    f"missing state-aware batch UI contract: {batch_contract}")
        for inline_edit_contract in ('class="item-texts item-text-edit"',
                                     'title="Edit card"',
                                     'onclick="openEditModal',
                                     'grid-template-columns:repeat(4,44px)'):
            require(inline_edit_contract in web,
                    f"missing direct card-text edit contract: {inline_edit_contract}")
        for colorful_icon in ("⭐", "👁", "▶️", "⏸️", "✏️", "⚙️", "🤖", "📋"):
            require(colorful_icon not in web,
                    f"colorful emoji remains in web controls: {colorful_icon}")
        require('id="displayLiveStatus"' not in web and
                'id="deckLiveStatus"' not in web and
                'class="live-status"' not in web,
                "persistent duplicate live-device status rows remain")

        # M9: the device settings live on the shared Settings screen, stored through the same
        # settings_store as the Web Manager with the Web Manager's ranges. Colours stay web-only.
        require(not (ROOT / "src/ui_menu.cpp").exists(),
                "the old MemoFrame device menu overlay is still built")
        for row in ('hande_row_slider("Brightness", 10, 100',
                    'hande_row_toggle("Dim at night"',
                    'hande_row_stepper("Starts", 0, 23',
                    'hande_row_stepper("Ends", 0, 23',
                    'hande_row_toggle("Screen off when idle"',
                    "kMinimumIdleScreenOffHours",
                    "kMaximumIdleScreenOffHours",
                    'hande_row_toggle("Auto-hide HUD"',
                    'hande_row_choice("Transition"',
                    "settings_store_update(",
                    "(percent * 255 + 50) / 100"):
            require(row in settings_ui,
                    f"device setting missing from Settings: {row}")
        for forbidden in ("top_text_rgb =", "bottom_text_rgb =",
                          "timezone_offset_minutes ="):
            require(forbidden not in settings_ui,
                    f"web-only setting edited on the device: {forbidden}")

        require("apply_display_policy(false);" in main_source,
                "runtime settings are not polled on the LVGL owner core")
        require("display_settings_policy::effective_brightness" in main_source,
                "night/idle brightness policy is not applied")
        require("cycle_engine_set_text_colors" in main_source,
                "independent text colors are not applied on the LVGL core")
        require('if (doc["hud_auto_hide"].is<bool>())' in web,
                "hud_auto_hide is not conditionally updated for backward compatibility")

        html_match = re.search(
            r'R"rawliteral\((.*)\)rawliteral";', web, flags=re.DOTALL
        )
        require(html_match is not None, "embedded web page not found")
        embedded_html = html_match.group(1)
        require("https://" not in embedded_html and
                "http://" not in embedded_html and
                "//cdn." not in embedded_html,
                "web manager contains an internet-dependent resource")
        require((ROOT / "third_party/coloris/LICENSE").is_file(),
                "vendored Coloris license is missing")
        require((ROOT / "src/coloris_assets.h").is_file(),
                "embedded Coloris firmware assets are missing")
        scripts = re.findall(
            r"<script>(.*?)</script>", embedded_html, flags=re.DOTALL
        )
        require(len(scripts) == 1, "expected exactly one inline script")
        script_path = Path(temp) / "manager.js"
        script_path.write_text(scripts[0], encoding="utf-8")
        subprocess.run(["node", "--check", str(script_path)], check=True)

    print("PASS MemoFrame web-first settings policy and UI contract")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
