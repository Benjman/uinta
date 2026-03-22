#!/usr/bin/env bash
# Generates the MSDF atlas (<out>.png and <out>.json) that `uinta::Font` loads.
#
# Requires https://github.com/Chlumsky/msdf-atlas-gen. Set MSDF_ATLAS_GEN if it isn't on the PATH.
# The generated files are committed, so this is only needed to add a font or change its characters.
set -euo pipefail

if [[ $# -ne 2 ]]; then
  echo "Usage: $0 <font.ttf> <out>" >&2
  echo "e.g.:  $0 src/app/res/font/JetBrains-Mono-Nerd-Font-Complete.ttf src/app/res/font/JetBrainsMono" >&2
  exit 1
fi

# ASCII, Latin-1, common punctuation, arrows, and U+FFFD, which stands in for missing characters.
charset="[0x20, 0x7E], [0xA0, 0xFF], [0x2013, 0x2014], [0x2018, 0x201A], [0x201C, 0x201E], 0x2022, 0x2026,
  0x20AC, 0x2122, [0x2190, 0x2193], 0xFFFD"

"${MSDF_ATLAS_GEN:-msdf-atlas-gen}" \
  -font "$1" -chars "$charset" \
  -type msdf -format png -size 48 -pxrange 6 -yorigin bottom -pots \
  -imageout "$2.png" -json "$2.json"
