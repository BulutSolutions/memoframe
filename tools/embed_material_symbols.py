#!/usr/bin/env python3
"""Embed the curated Material Symbols TTF subset for the local web manager."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
source = ROOT / "fonts/MaterialSymbolsOutlined-MemoFrame.ttf"
output = ROOT / "src/material_symbols_font.h"
data = source.read_bytes()

lines = [
    "// Generated from fonts/MaterialSymbolsOutlined-MemoFrame.ttf.\n",
    "// Google Material Symbols, Apache License 2.0.\n",
    "#pragma once\n#include <stddef.h>\n#include <stdint.h>\n#include <pgmspace.h>\n\n",
    "static const uint8_t kMaterialSymbolsFont[] PROGMEM = {\n",
]
for offset in range(0, len(data), 16):
    chunk = data[offset : offset + 16]
    lines.append("    " + ", ".join(f"0x{byte:02X}" for byte in chunk) + ",\n")
lines.extend([
    "};\n\n",
    "static const size_t kMaterialSymbolsFontSize = "
    "sizeof(kMaterialSymbolsFont);\n",
])
output.write_text("".join(lines), encoding="utf-8")
