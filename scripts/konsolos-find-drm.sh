#!/bin/sh
# Finds the DRM card that has a connected connector.
# On the Pi 5, v3d (rendering only) and vc4 (display) are separate cards in no fixed order.
# Output: /dev/dri/cardN and the names of the connected connectors
for status in /sys/class/drm/card*-*/status; do
    [ -f "$status" ] || continue
    if [ "$(cat "$status")" = "connected" ]; then
        conn="$(basename "$(dirname "$status")")"   # e.g. card1-DPI-1
        card="${conn%%-*}"
        echo "/dev/dri/$card $conn"
    fi
done
