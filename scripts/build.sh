#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

build_type="Release"
for arg in "$@"; do
    case "$arg" in
        --release) build_type="Release" ;;
        --debug) build_type="Debug" ;;
        -h|--help)
            echo "Uso: scripts/build.sh [--release|--debug]"
            exit 0
            ;;
        *)
            echo "Opção desconhecida: $arg" >&2
            exit 2
            ;;
    esac
done

missing=()
for tool in cmake ninja pkg-config g++; do
    command -v "$tool" >/dev/null 2>&1 || missing+=("$tool")
done
for module in Qt6Core Qt6Gui Qt6Widgets Qt6Network Qt6Concurrent Qt6Svg Qt6Test libgit2 vterm gl; do
    pkg-config --exists "$module" 2>/dev/null || missing+=("$module")
done

if [[ ${#missing[@]} -gt 0 ]]; then
    echo "Faltam dependências de build: ${missing[*]}" >&2
    echo "Instale com: scripts/install-deps.sh (use --yes para instalar no apt)." >&2
    exit 1
fi

cmake -S "$root" -B "$root/build" -G Ninja -DCMAKE_BUILD_TYPE="$build_type"
cmake --build "$root/build"
