#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
binary="$root/build/src/app/belka-ide"

if [[ ! -x "$binary" ]]; then
    "$root/scripts/build.sh"
fi

if ! command -v herdr >/dev/null 2>&1; then
    echo "A Belka precisa do herdr: https://herdr.dev" >&2
fi

exec "$binary" "$@"
