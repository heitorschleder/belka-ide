#!/usr/bin/env bash
set -euo pipefail

REPO="thiemmerich/belka-ide"
APPIMAGE_NAME="Belka_IDE-x86_64.AppImage"
KEEP_VERSIONS=2
BINARIES=(belka-ide belka-server belka-mcp)

: "${HOME:?HOME não está definido}"
opt_root="$HOME/.local/opt/belka-ide"
bin_dir="$HOME/.local/bin"
apps_dir="$HOME/.local/share/applications"
icon_dir="$HOME/.local/share/icons/hicolor/scalable/apps"
data_dir="$HOME/.local/share/belka"

version=""
appimage=""
uninstall=0

say() { printf '%s\n' "$*"; }
warn() { printf 'Aviso: %s\n' "$*" >&2; }
die() { printf 'Erro: %s\n' "$*" >&2; exit 1; }

usage() {
    cat <<'EOF'
Uso: install.sh [--version vX.Y.Z] [--appimage ARQUIVO] [--uninstall]

Sem opções, instala a última versão da Belka IDE em ~/.local.
Rodar de novo atualiza para a última versão.
  --version vX.Y.Z   instala uma versão específica
  --appimage ARQUIVO usa um AppImage já baixado
  --uninstall        remove a Belka IDE (os dados em ~/.local/share/belka são mantidos)
EOF
}

parse_args() {
    while [[ $# -gt 0 ]]; do
        case "$1" in
            --version)
                [[ $# -ge 2 ]] || die "--version pede uma versão, como v0.1.0"
                version="$2"
                shift 2
                ;;
            --version=*)
                version="${1#*=}"
                shift
                ;;
            --appimage)
                [[ $# -ge 2 ]] || die "--appimage pede o caminho do arquivo"
                appimage="$2"
                shift 2
                ;;
            --uninstall)
                uninstall=1
                shift
                ;;
            -h|--help)
                usage
                exit 0
                ;;
            *)
                usage >&2
                die "opção desconhecida: $1"
                ;;
        esac
    done
    if [[ -n "$version" && "$version" != v* && -z "$appimage" ]]; then
        version="v$version"
    fi
}

fetch() {
    local url="$1" dest="$2"
    if command -v curl >/dev/null 2>&1; then
        curl -fsSL --retry 2 -o "$dest" "$url" || die "não consegui baixar $url"
    elif command -v wget >/dev/null 2>&1; then
        wget -q -O "$dest" "$url" || die "não consegui baixar $url"
    else
        die "preciso de curl ou wget"
    fi
}

latest_tag() {
    local url="https://github.com/$REPO/releases/latest" location=""
    if command -v curl >/dev/null 2>&1; then
        location="$(curl -fsSIL -o /dev/null -w '%{url_effective}' "$url" || true)"
    elif command -v wget >/dev/null 2>&1; then
        location="$(wget --max-redirect=0 -S -O /dev/null "$url" 2>&1 \
            | sed -n 's/^ *[Ll]ocation: *//p' | tail -n 1 | tr -d '\r' || true)"
    else
        die "preciso de curl ou wget"
    fi
    local tag="${location##*/}"
    [[ "$tag" == v* ]] || die "não consegui descobrir a última versão da Belka IDE"
    printf '%s\n' "$tag"
}

local_label() {
    local hash=""
    if command -v sha256sum >/dev/null 2>&1; then
        hash="$(sha256sum "$1" | cut -c1-12)"
    else
        hash="$(date +%Y%m%d%H%M%S)"
    fi
    printf 'local-%s\n' "$hash"
}

belka_wrapper_points_here() {
    [[ -f "$1" ]] && grep -qF "$opt_root/" "$1"
}

check_wrapper_free() {
    local target="$bin_dir/$1"
    if [[ -e "$target" ]] && ! belka_wrapper_points_here "$target"; then
        die "$target já existe e não é da Belka IDE; mova-o e rode de novo"
    fi
}

write_wrapper() {
    local name="$1" target="$bin_dir/$1"
    check_wrapper_free "$name"
    cat >"$target.new" <<EOF
#!/usr/bin/env bash
root='$opt_root/current'
exec "\$root/usr/bin/$name" "\$@"
EOF
    chmod 755 "$target.new"
    mv -f "$target.new" "$target"
    say "  comando: $target"
}

install_version() {
    local stage="$opt_root/.staging-$ver" image="$opt_root/.staging-$ver.AppImage"
    rm -rf "$stage" "$image"
    mkdir -p "$stage"
    if [[ -n "$appimage" ]]; then
        cp "$appimage" "$image"
    else
        say "Baixando $APPIMAGE_NAME da versão $ver..."
        fetch "https://github.com/$REPO/releases/download/$ver/$APPIMAGE_NAME" "$image"
    fi
    chmod 755 "$image"
    if ! (cd "$stage" && "$image" --appimage-extract >/dev/null 2>&1); then
        rm -rf "$stage" "$image"
        die "não consegui extrair o AppImage"
    fi
    rm -f "$image"
    if [[ ! -d "$stage/squashfs-root" ]]; then
        rm -rf "$stage"
        die "a extração não gerou squashfs-root"
    fi
    local name
    for name in "${BINARIES[@]}"; do
        if [[ ! -x "$stage/squashfs-root/usr/bin/$name" ]]; then
            rm -rf "$stage"
            die "o AppImage não traz usr/bin/$name"
        fi
    done
    rm -rf "$dest"
    mv "$stage/squashfs-root" "$dest"
    rm -rf "$stage"
    say "  versão extraída: $dest"
}

first_existing() {
    local candidate
    for candidate in "$@"; do
        if [[ -f "$candidate" ]]; then
            printf '%s\n' "$candidate"
            return 0
        fi
    done
    return 1
}

install_desktop() {
    local desktop icon
    if desktop="$(first_existing "$dest/usr/share/applications/belka-ide.desktop" "$dest/belka-ide.desktop")"; then
        mkdir -p "$apps_dir"
        sed -e "s|^Exec=.*|Exec=$bin_dir/belka-ide %U|" -e "s|^TryExec=.*|TryExec=$bin_dir/belka-ide|" \
            "$desktop" >"$apps_dir/belka-ide.desktop.new"
        mv -f "$apps_dir/belka-ide.desktop.new" "$apps_dir/belka-ide.desktop"
        say "  atalho: $apps_dir/belka-ide.desktop"
    else
        warn "o AppImage não traz belka-ide.desktop; o atalho não foi criado"
    fi
    if icon="$(first_existing "$dest/usr/share/icons/hicolor/scalable/apps/belka-ide.svg" "$dest/belka-ide.svg")"; then
        mkdir -p "$icon_dir"
        cp -f "$icon" "$icon_dir/belka-ide.svg"
        say "  ícone: $icon_dir/belka-ide.svg"
    else
        warn "o AppImage não traz o ícone belka-ide.svg"
    fi
    if command -v update-desktop-database >/dev/null 2>&1; then
        update-desktop-database "$apps_dir" >/dev/null 2>&1 || true
    fi
}

activate() {
    local previous=""
    if [[ -L "$opt_root/current" ]]; then
        previous="$(basename "$(readlink "$opt_root/current")")"
    fi
    touch "$dest"
    ln -sfn "$dest" "$opt_root/.current.new"
    if ! mv -Tf "$opt_root/.current.new" "$opt_root/current" 2>/dev/null; then
        rm -f "$opt_root/current"
        mv -f "$opt_root/.current.new" "$opt_root/current"
    fi
    say "  atual: $opt_root/current -> $ver"
    if [[ -n "$previous" && "$previous" != "$ver" ]]; then
        say "Atualizado de $previous para $ver."
        say "O belka-server que está rodando continua na versão $previous; as novidades dele entram no próximo reinício."
    fi
}

versions_in_use() {
    local real_root link target
    real_root="$(readlink -f "$opt_root")"
    for link in "${BELKA_PROC_DIR:-/proc}"/[0-9]*/exe; do
        target="$(readlink "$link" 2>/dev/null)" || continue
        case "$target" in
            "$real_root"/*)
                target="${target#"$real_root"/}"
                printf '%s\n' "${target%%/*}"
                ;;
        esac
    done | sort -u
}

prune() {
    local current count=0 dir in_use
    current="$(basename "$(readlink -f "$opt_root/current")")"
    in_use="$(versions_in_use)"
    while IFS= read -r dir; do
        dir="${dir%/}"
        [[ -L "$dir" ]] && continue
        count=$((count + 1))
        if (( count <= KEEP_VERSIONS )) || [[ "$(basename "$dir")" == "$current" ]]; then
            continue
        fi
        if grep -qxF "$(basename "$dir")" <<<"$in_use"; then
            say "  versão antiga mantida porque está em uso: $dir"
            continue
        fi
        rm -rf "$dir"
        say "  versão antiga removida: $dir"
    done < <(ls -1dt -- "$opt_root"/*/ 2>/dev/null)
}

check_path() {
    case ":$PATH:" in
        *":$bin_dir:"*) ;;
        *) warn "$bin_dir não está no PATH. Adicione ao seu shell: export PATH=\"$bin_dir:\$PATH\"" ;;
    esac
}

do_install() {
    if [[ -n "$appimage" ]]; then
        [[ -f "$appimage" ]] || die "arquivo não encontrado: $appimage"
        ver="${version:-$(local_label "$appimage")}"
    else
        ver="${version:-$(latest_tag)}"
        [[ "$ver" == v* ]] || ver="v$ver"
    fi
    [[ "$ver" =~ ^v?[0-9A-Za-z][0-9A-Za-z._-]*$ && "$ver" != current ]] || die "versão inválida: $ver"
    dest="$opt_root/$ver"

    say "Instalando Belka IDE $ver em $HOME/.local"
    local name
    for name in "${BINARIES[@]}"; do
        check_wrapper_free "$name"
    done
    mkdir -p "$opt_root" "$bin_dir"

    if [[ -x "$dest/usr/bin/belka-server" ]]; then
        say "  versão $ver já está em $dest"
    else
        install_version
    fi

    activate
    for name in "${BINARIES[@]}"; do
        write_wrapper "$name"
    done
    install_desktop
    prune
    check_path

    say ""
    say "Pronto. Abra com: belka-ide (ou pelo menu de aplicativos)."
    say "Os dados ficam em $data_dir e não mudam com a atualização."
    say "O MCP do Claude Code não é configurado por este script: abra Configurações na Belka, que mostra o comando."
}

do_uninstall() {
    if [[ -d "$opt_root" ]]; then
        rm -rf "$opt_root"
        say "  removido: $opt_root"
    fi
    local name target
    for name in "${BINARIES[@]}"; do
        target="$bin_dir/$name"
        if belka_wrapper_points_here "$target"; then
            rm -f "$target"
            say "  removido: $target"
        fi
    done
    local file
    for file in "$apps_dir/belka-ide.desktop" "$icon_dir/belka-ide.svg"; do
        if [[ -e "$file" ]]; then
            rm -f "$file"
            say "  removido: $file"
        fi
    done
    if command -v update-desktop-database >/dev/null 2>&1 && [[ -d "$apps_dir" ]]; then
        update-desktop-database "$apps_dir" >/dev/null 2>&1 || true
    fi
    say ""
    say "Belka IDE removida. Os dados em $data_dir foram mantidos; apague essa pasta à mão se quiser."
}

parse_args "$@"
if (( uninstall )); then
    do_uninstall
else
    do_install
fi
