#!/bin/bash
# usage: make-icns.sh <QForge binary> <output.icns>
set -euo pipefail

work="$(mktemp -d "$(dirname "$2")/icon.XXXXXX")"
trap 'rm -rf "$work"' EXIT
iconset="$work/QForge.iconset"
mkdir "$iconset"
for size in 16 32 128 256 512; do
    "$1" --write-icon "$iconset/icon_${size}x${size}.png" "$size"
    "$1" --write-icon "$iconset/icon_${size}x${size}@2x.png" "$((size * 2))"
done
iconutil -c icns "$iconset" -o "$2"
