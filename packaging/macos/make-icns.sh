#!/bin/sh
# -----------------------------------------------------------------------------
# Generate packaging/macos/cyberiada.icns from the editor icons (macOS only:
# uses sips + iconutil): the small sizes drawn with widened lines
# (images/cyberiada-<n>.png of images/make-icons.py), the 256 px images/cyberiada.png,
# the larger sizes scaled from it. build-macos.sh runs this before configuring the
# editor, so the .app carries the icon; it is a no-op error elsewhere.
#
# Copyright (C) 2026 Alexey Fedoseev <aleksey@fedoseev.net>  (GNU LGPL v3+)
# -----------------------------------------------------------------------------
set -eu

here=$(cd "$(dirname "$0")" && pwd)
images="$here/../../images"
src="$images/cyberiada.png"
out="$here/cyberiada.icns"

command -v sips >/dev/null 2>&1 && command -v iconutil >/dev/null 2>&1 \
    || { echo "sips/iconutil not found (run on macOS)" >&2; exit 1; }
[ -f "$src" ] || { echo "source icon not found: $src" >&2; exit 1; }

work=$(mktemp -d)
iconset="$work/cyberiada.iconset"
mkdir -p "$iconset"
# one entry: the drawn picture of that size if there is one, else the 256 px one scaled
put() {
    drawn="$images/cyberiada-$2.png"
    [ "$2" -eq 256 ] && drawn="$src"
    if [ -f "$drawn" ]; then cp "$drawn" "$iconset/$1.png"
    else sips -z "$2" "$2" "$src" --out "$iconset/$1.png" >/dev/null; fi
}
for s in 16 32 128 256 512; do
    put "icon_${s}x${s}" "$s"
    put "icon_${s}x${s}@2x" $((s * 2))
done
iconutil -c icns "$iconset" -o "$out"
rm -rf "$work"
echo "wrote $out"
