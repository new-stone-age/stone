#!/usr/bin/env bash
# Reproduce the gallery from the built game. Use the software GLX driver so
# capture works on machines whose discrete graphics device is unavailable.
set -euo pipefail
cd "$(dirname "$0")/.."
unset WAYLAND_DISPLAY
export __GLX_VENDOR_LIBRARY_NAME=mesa LIBGL_ALWAYS_SOFTWARE=1

showcase=../../assets/showcase
mkdir -p out/work/gallery "$showcase"
capture_solstice_frame() {
    local name="$1" shot="$2" time="$3"
    local filename="solstice3d_$name.png" tmp="out/work/gallery/$name"
    ./out/solstice3d --assets assets --width 1600 --height 900 --no-hud \
        --shot "$shot" --time "$time" --screenshot "$tmp.png" >"$tmp.log"
    if [[ "$(grep -c ' triangles, ' "$tmp.log")" != 8 ]]; then
        cat "$tmp.log" >&2
        echo "Gallery capture requires the eight Blender assets." >&2
        exit 1
    fi
    if command -v magick >/dev/null; then
        # The game's PNG writer prioritizes portability. Deflate again for
        # distribution, requiring every decoded RGB byte to stay identical.
        magick "$tmp.png" -strip -define png:compression-level=9 "PNG24:$tmp-packed.png"
        cmp <(magick "$tmp.png" -depth 8 RGB:-) <(magick "$tmp-packed.png" -depth 8 RGB:-)
        cp "$tmp-packed.png" "out/$filename"
    else
        cp "$tmp.png" "out/$filename"
    fi
    cp "out/$filename" "$showcase/$filename"
    cmp "out/$filename" "$showcase/$filename"
    echo "Captured $filename ($shot at $time)"
}
capture_solstice_frame night river 0.94
capture_solstice_frame dusk valley 0.736
capture_solstice_frame day river 0.35
capture_solstice_frame mammoth mammoth 0.355
capture_solstice_frame sanctuary sanctuary 0.727
capture_solstice_frame camp camp 0.91
