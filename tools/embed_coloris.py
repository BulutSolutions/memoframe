#!/usr/bin/env python3
"""Embed the pinned Coloris assets for the offline web manager."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
VENDOR = ROOT / "third_party" / "coloris"
OUTPUT = ROOT / "src" / "coloris_assets.h"


def emit_array(lines: list[str], symbol: str, data: bytes) -> None:
    lines.append(f"static const uint8_t {symbol}[] PROGMEM = {{\n")
    for offset in range(0, len(data), 16):
        chunk = data[offset : offset + 16]
        lines.append("    " + ", ".join(f"0x{byte:02X}" for byte in chunk) + ",\n")
    lines.append("};\n")
    lines.append(f"static const size_t {symbol}Size = sizeof({symbol});\n\n")


lines = [
    "// Generated from Coloris v0.25.0 vendored assets.\n",
    "// Coloris is MIT licensed; see third_party/coloris/LICENSE.\n",
    "#pragma once\n#include <stddef.h>\n#include <stdint.h>\n#include <pgmspace.h>\n\n",
]
emit_array(lines, "kColorisCss", (VENDOR / "coloris.min.css").read_bytes())
emit_array(lines, "kColorisJs", (VENDOR / "coloris.min.js").read_bytes())
OUTPUT.write_text("".join(lines), encoding="utf-8")
