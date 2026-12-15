#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
if [[ "$(uname -s)" == "Darwin" ]]; then
    binary="$root/build/src/app/belka-ide.app/Contents/MacOS/belka-ide"
else
    binary="$root/build/src/app/belka-ide"
fi

if [[ ! -x "$binary" ]]; then
    "$root/scripts/build.sh"
fi

if ! command -v herdr >/dev/null 2>&1; then
    echo "A Belka precisa do herdr: https://herdr.dev" >&2
fi

exec "$binary" "$@"
