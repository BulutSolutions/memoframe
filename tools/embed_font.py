#!/usr/bin/env python3
"""Convert the generated MemoFrame TTF subset into a deterministic C header."""

from pathlib import Path
import sys


def main() -> int:
    if len(sys.argv) != 3:
        raise SystemExit("usage: embed_font.py INPUT.ttf OUTPUT.h")
    source = Path(sys.argv[1])
    output = Path(sys.argv[2])
    data = source.read_bytes()
    lines = [
        "// Generated from fonts/NotoSans-MemoFrame.ttf — do not edit by hand.\n",
        "// Noto Sans (SIL OFL 1.1), Latin-1 + Latin Extended-A subset.\n",
        "// Regenerate with tools/build_font.sh\n",
        "#pragma once\n#include <stdint.h>\n#include <stddef.h>\n\n",
        "static const uint8_t kNotoSansTR[] = {\n",
    ]
    for offset in range(0, len(data), 16):
        chunk = data[offset : offset + 16]
        lines.append("    " + ", ".join(f"0x{byte:02X}" for byte in chunk) + ",\n")
    lines.extend([
        "};\n\n",
        "static const size_t kNotoSansTRSize = sizeof(kNotoSansTR);\n",
    ])
    output.write_text("".join(lines), encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
