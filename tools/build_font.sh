#!/usr/bin/env bash
# Regenerate the embedded Turkish font subset.
# Turkish spans Latin-1 and Latin Extended-A. Include both complete blocks so
# Turkish circumflex vowels (â/î/û), imported names and punctuation do not turn
# into missing-glyph boxes when library content evolves.
set -euo pipefail
cd "$(dirname "$0")/.."
python3 -m fontTools.subset fonts/NotoSans-Regular.ttf \
  --unicodes="U+0020-007E,U+00A0-017F,U+2010-2027,U+20AC" \
  --output-file=fonts/NotoSans-MemoFrame.ttf \
  --drop-tables+=GSUB,GPOS,GDEF --no-hinting --desubroutinize
python3 tools/embed_font.py fonts/NotoSans-MemoFrame.ttf src/font_notosans_tr.h
echo "subset: $(stat -f%z fonts/NotoSans-MemoFrame.ttf) bytes"
