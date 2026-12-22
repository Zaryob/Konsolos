#!/usr/bin/env bash
# Generates the PNG files of the konsolos Plymouth theme with ImageMagick.
# Usage: plymouth/make-assets.sh   (from the top of the repository)
set -euo pipefail

here="$(cd "$(dirname "$0")" && pwd)"
out="$here/konsolos/images"
mkdir -p "$out"

AMBER="#F5A524"
MUTED="#8B98A5"
DIM="#262E37"

font_bold="$(fc-match -f '%{file}' 'JetBrains Mono:bold')"
font_reg="$(fc-match -f '%{file}' 'JetBrains Mono')"

# The "konsolos ~" text logo on a transparent background
convert -background none -fill "$AMBER" -font "$font_bold" -pointsize 64 label:"konsolos" "$out/_konsolos.png"
convert -background none -fill "$MUTED" -font "$font_reg" -pointsize 64 label:" ~" "$out/_tilde.png"
convert "$out/_konsolos.png" -size 2x1 xc:none "$out/_tilde.png" -gravity center -background none +append +repage -trim +repage "$out/logo.png"
rm -f "$out/_konsolos.png" "$out/_tilde.png"

# Blinking block cursor (close to the logo's line height)
convert -size 30x54 xc:"$AMBER" "$out/cursor.png"

# Segments of the progress bar
convert -size 22x8 xc:none -fill "$AMBER" -draw "roundrectangle 0,0 21,7 3,3" "$out/seg-on.png"
convert -size 22x8 xc:none -fill "$DIM"   -draw "roundrectangle 0,0 21,7 3,3" "$out/seg-off.png"

# Password box and hidden character dot (for encrypted disks and similar questions)
convert -size 300x40 xc:none -fill "#161B21" -stroke "$AMBER" -strokewidth 2 \
  -draw "roundrectangle 1,1 298,38 8,8" -depth 8 "$out/entry.png"
convert -size 10x10 xc:none -fill "$AMBER" -draw "circle 5,5 5,1" "$out/bullet.png"

# Plain background for the preview (not used in the theme)

echo "Images created: $out"
ls -1 "$out"
