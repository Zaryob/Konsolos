#!/bin/sh
# Ekrana bağlı (connected) bir bağlayıcısı olan DRM kartını bulur.
# Pi 5'te v3d (yalnızca çizim) ve vc4 (ekran) ayrı kartlardır; sıraları sabit değildir.
# Çıktı: /dev/dri/cardN ve bağlı bağlayıcıların adları
for status in /sys/class/drm/card*-*/status; do
    [ -f "$status" ] || continue
    if [ "$(cat "$status")" = "connected" ]; then
        conn="$(basename "$(dirname "$status")")"   # ör. card1-DPI-1
        card="${conn%%-*}"
        echo "/dev/dri/$card $conn"
    fi
done
