#!/usr/bin/env python3
"""Verify MemoFrame's embedded source subset covers Turkish and common text."""

from pathlib import Path
from fontTools.ttLib import TTFont

ROOT = Path(__file__).resolve().parents[1]
REQUIRED = (
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789"
    "ÇÖÜçöüĞğİıŞşÂÎÛâîû"
    "‘’“”–—…°€"
)

font = TTFont(ROOT / "fonts/NotoSans-MemoFrame.ttf")
cmap = {codepoint for table in font["cmap"].tables for codepoint in table.cmap}
missing = sorted({char for char in REQUIRED if ord(char) not in cmap})
if missing:
    raise SystemExit("missing font glyphs: " + " ".join(
        f"{char}=U+{ord(char):04X}" for char in missing
    ))
print("PASS MemoFrame Turkish font coverage")
