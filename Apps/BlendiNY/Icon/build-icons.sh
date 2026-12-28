#!/bin/sh
# Draws Icon.icns and Icon.ico from Icon.svg. macOS only.
# Usage: build-icons.sh <path to a built eacp-icon-tool>
set -eu

icon_tool=$1
here=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

drawing=$work/Icon.png
iconset=$work/Icon.iconset
mkdir "$iconset"
sips -s format png "$here/Icon.svg" -o "$drawing" > /dev/null

draw()
{
    sips -z "$1" "$1" "$drawing" -o "$iconset/icon_$2.png" > /dev/null
}

# No 16 or 32: macOS 27 sets those on a grey tray, but scales 128 down cleanly.
for points in 128 256 512; do
    draw $points "${points}x${points}"
    draw $((points * 2)) "${points}x${points}@2x"
done

iconutil -c icns "$iconset" -o "$here/Icon.icns"
"$icon_tool" --format ico --in "$drawing" --out "$here/Icon.ico"
