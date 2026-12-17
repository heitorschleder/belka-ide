#!/usr/bin/env bash
set -euo pipefail

script="$1"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

fake_template="$work/fake-template.sh"
cat >"$fake_template" <<'EOF'
#!/usr/bin/env bash
set -euo pipefail
if [[ "${1:-}" != "--appimage-extract" ]]; then
    echo "fake AppImage __LABEL__"
    exit 0
fi
mkdir -p squashfs-root/usr/bin squashfs-root/usr/share/applications squashfs-root/usr/share/icons/hicolor/scalable/apps
for name in belka-ide belka-server belka-mcp; do
    printf '#!/bin/sh\necho "%s __LABEL__ $*"\n' "$name" >"squashfs-root/usr/bin/$name"
    chmod +x "squashfs-root/usr/bin/$name"
done
printf '#!/bin/sh\nexec "$(dirname "$0")/usr/bin/belka-ide" "$@"\n' >squashfs-root/AppRun
chmod +x squashfs-root/AppRun
printf '[Desktop Entry]\nType=Application\nName=Belka IDE\nExec=AppRun %%U\nTryExec=AppRun\nIcon=belka-ide\n' \
    >squashfs-root/usr/share/applications/belka-ide.desktop
printf '<svg xmlns="http://www.w3.org/2000/svg"/>\n' >squashfs-root/usr/share/icons/hicolor/scalable/apps/belka-ide.svg
EOF

make_fake() {
    local label="$1" file="$2"
    mkdir -p "$(dirname "$file")"
    sed "s/__LABEL__/$label/g" "$fake_template" >"$file"
    chmod +x "$file"
}

home="$work/home"
mkdir -p "$home"
export HOME="$home"
opt="$home/.local/opt/belka-ide"
bin="$home/.local/bin"
apps="$home/.local/share/applications"
icons="$home/.local/share/icons/hicolor/scalable/apps"

fail() {
    echo "FALHOU: $*" >&2
    exit 1
}

check() {
    local description="$1"
    shift
    if ! "$@"; then
        fail "$description"
    fi
}

make_fake v0.1.0 "$work/fake/v0.1.0.AppImage"
make_fake v0.2.0 "$work/fake/v0.2.0.AppImage"
make_fake v0.3.0 "$work/fake/v0.3.0.AppImage"
make_fake v0.4.0 "$work/fake/v0.4.0.AppImage"

mkdir -p "$bin"
printf '#!/bin/sh\necho outro\n' >"$bin/belka-mcp"
chmod +x "$bin/belka-mcp"
if bash "$script" --appimage "$work/fake/v0.1.0.AppImage" --version v0.1.0 >"$work/taken.log" 2>&1; then
    fail "instalação com belka-mcp alheio deveria falhar"
fi
check "comando alheio citado" grep -q "$bin/belka-mcp" "$work/taken.log"
check "comando alheio preservado" test "$("$bin/belka-mcp")" = "outro"
check "nada extraído com comando alheio" test ! -e "$opt"
for name in belka-ide belka-server; do
    check "comando $name não criado com comando alheio" test ! -e "$bin/$name"
done
rm -f "$bin/belka-mcp"

bash "$script" --appimage "$work/fake/v0.1.0.AppImage" --version v0.1.0 >"$work/first.log"

check "versão extraída" test -x "$opt/v0.1.0/usr/bin/belka-server"
check "current aponta para v0.1.0" test "$(readlink "$opt/current")" = "$opt/v0.1.0"
for name in belka-ide belka-server belka-mcp; do
    check "comando $name criado" test -x "$bin/$name"
    check "comando $name roda" test "$("$bin/$name" ping)" = "$name v0.1.0 ping"
    check "comando $name não exporta variáveis Qt ou de biblioteca" \
        bash -c '! grep -qE "LD_LIBRARY_PATH|QT_" "$1"' _ "$bin/$name"
done
check "desktop com Exec absoluto" grep -qx "Exec=$bin/belka-ide %U" "$apps/belka-ide.desktop"
check "desktop com TryExec absoluto" grep -qx "TryExec=$bin/belka-ide" "$apps/belka-ide.desktop"
check "ícone instalado" test -f "$icons/belka-ide.svg"
check "log cita o caminho do comando" grep -q "$bin/belka-server" "$work/first.log"

bash "$script" --appimage "$work/fake/v0.1.0.AppImage" --version v0.1.0 >"$work/again.log"
check "segunda execução mantém current" test "$(readlink "$opt/current")" = "$opt/v0.1.0"
check "segunda execução não duplica versão" test "$(find "$opt" -mindepth 1 -maxdepth 1 -type d | wc -l)" -eq 1
check "segunda execução mantém comando" test "$("$bin/belka-ide" x)" = "belka-ide v0.1.0 x"

bash "$script" --appimage "$work/fake/v0.2.0.AppImage" --version v0.2.0 >"$work/update.log"
check "atualização troca current" test "$(readlink "$opt/current")" = "$opt/v0.2.0"
check "atualização mantém v0.1.0" test -d "$opt/v0.1.0"
check "comando segue current" test "$("$bin/belka-server" x)" = "belka-server v0.2.0 x"
check "atualização avisa sobre o servidor" grep -q "próximo reinício" "$work/update.log"

bash "$script" --appimage "$work/fake/v0.3.0.AppImage" --version v0.3.0 >"$work/update2.log"
check "terceira versão vira current" test "$(readlink "$opt/current")" = "$opt/v0.3.0"
check "guarda só duas versões" test "$(find "$opt" -mindepth 1 -maxdepth 1 -type d | wc -l)" -eq 2
check "v0.1.0 foi removida" test ! -e "$opt/v0.1.0"
check "v0.2.0 mantida" test -d "$opt/v0.2.0"

mkdir -p "$work/proc/4242"
ln -s "$(cd "$opt" && pwd -P)/v0.2.0/usr/bin/belka-server" "$work/proc/4242/exe"
BELKA_PROC_DIR="$work/proc" bash "$script" --appimage "$work/fake/v0.4.0.AppImage" --version v0.4.0 >"$work/update3.log"
check "quarta versão vira current" test "$(readlink "$opt/current")" = "$opt/v0.4.0"
check "versão em uso mantida" test -d "$opt/v0.2.0"
check "versão em uso citada" grep -q "em uso: $opt/v0.2.0" "$work/update3.log"
check "v0.3.0 mantida como anterior" test -d "$opt/v0.3.0"

mkdir -p "$home/.local/share/belka"
touch "$home/.local/share/belka/marcador"
bash "$script" --uninstall >"$work/uninstall.log"
check "opt removido" test ! -e "$opt"
for name in belka-ide belka-server belka-mcp; do
    check "comando $name removido" test ! -e "$bin/$name"
done
check "desktop removido" test ! -e "$apps/belka-ide.desktop"
check "ícone removido" test ! -e "$icons/belka-ide.svg"
check "dados preservados" test -f "$home/.local/share/belka/marcador"
check "saída cita dados preservados" grep -q "$home/.local/share/belka" "$work/uninstall.log"
check "~/.claude não foi tocado" test ! -e "$home/.claude"

echo "install.sh: todos os testes passaram"
