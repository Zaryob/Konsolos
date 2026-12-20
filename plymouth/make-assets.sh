#!/usr/bin/env bash
# pt35 Plymouth temasının PNG dosyalarını ImageMagick ile üretir.
# Kullanım: plymouth/make-assets.sh   (depo kökünden)
set -euo pipefail

here="$(cd "$(dirname "$0")" && pwd)"
out="$here/pt35/images"
mkdir -p "$out"

AMBER="#F5A524"
MUTED="#8B98A5"
DIM="#262E37"

font_bold="$(fc-match -f '%{file}' 'JetBrains Mono:bold')"
font_reg="$(fc-match -f '%{file}' 'JetBrains Mono')"

# "pt35 ~" yazı logosu, şeffaf zemin
convert -background none -fill "$AMBER" -font "$font_bold" -pointsize 64 label:"pt35" "$out/_pt35.png"
convert -background none -fill "$MUTED" -font "$font_reg" -pointsize 64 label:" ~" "$out/_tilde.png"
convert "$out/_pt35.png" -size 2x1 xc:none "$out/_tilde.png" -gravity center -background none +append +repage -trim +repage "$out/logo.png"
rm -f "$out/_pt35.png" "$out/_tilde.png"

# Yanıp sönen blok imleç (logo satır yüksekliğine yakın)
convert -size 30x54 xc:"$AMBER" "$out/cursor.png"

# İlerleme çubuğu parçaları
convert -size 22x8 xc:none -fill "$AMBER" -draw "roundrectangle 0,0 21,7 3,3" "$out/seg-on.png"
convert -size 22x8 xc:none -fill "$DIM"   -draw "roundrectangle 0,0 21,7 3,3" "$out/seg-off.png"

# Parola kutusu ve gizli karakter noktası (şifreli disk vb. sorular için)
convert -size 300x40 xc:none -fill "#161B21" -stroke "$AMBER" -strokewidth 2 \
  -draw "roundrectangle 1,1 298,38 8,8" -depth 8 "$out/entry.png"
convert -size 10x10 xc:none -fill "$AMBER" -draw "circle 5,5 5,1" "$out/bullet.png"

# Önizleme için tek renk zemin (temada kullanılmıyor)

echo "Görseller üretildi: $out"
ls -1 "$out"
