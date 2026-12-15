#!/usr/bin/env bash
set -euo pipefail

if [[ $# -ne 2 ]]; then
    echo "Uso: packaging/macos/make-icns.sh <entrada.svg> <saida.icns>" >&2
    exit 2
fi

svg="$1"
out="$2"

for tool in rsvg-convert iconutil; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        echo "Falta $tool (rsvg-convert vem de: brew install librsvg; iconutil só existe no macOS)." >&2
        exit 1
    fi
done

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
iconset="$work/belka-ide.iconset"
mkdir "$iconset"

render() {
    rsvg-convert -w "$1" -h "$1" "$svg" -o "$iconset/$2"
}

render 16 icon_16x16.png
render 32 icon_16x16@2x.png
render 32 icon_32x32.png
render 64 icon_32x32@2x.png
render 128 icon_128x128.png
render 256 icon_128x128@2x.png
render 256 icon_256x256.png
render 512 icon_256x256@2x.png
render 512 icon_512x512.png
render 1024 icon_512x512@2x.png

iconutil -c icns "$iconset" -o "$out"
