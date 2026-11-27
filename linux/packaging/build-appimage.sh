#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
SRC="$ROOT/linux"
OUT="$1"

: "${OUT:?usage: build-appimage.sh <output.AppDir or .AppImage>}"

APPDIR="$OUT/AppDir"
mkdir -p "$APPDIR"

make -C "$SRC" clean
make -C "$SRC" PREFIX=/usr

install -Dm755 "$SRC/search-browser" "$APPDIR/usr/bin/search-browser"
install -Dm644 "$SRC/data/search.svg" \
    "$APPDIR/usr/share/icons/hicolor/scalable/apps/io.github.fakerdoeslinux.SearchLinux.svg"
install -Dm644 "$SRC/data/io.github.fakerdoeslinux.SearchLinux.desktop" \
    "$APPDIR/usr/share/applications/io.github.fakerdoeslinux.SearchLinux.desktop"
cp "$APPDIR/usr/share/applications/io.github.fakerdoeslinux.SearchLinux.desktop" \
    "$APPDIR/io.github.fakerdoeslinux.SearchLinux.desktop"
cp "$APPDIR/usr/share/icons/hicolor/scalable/apps/io.github.fakerdoeslinux.SearchLinux.svg" \
    "$APPDIR/io.github.fakerdoeslinux.SearchLinux.svg"
install -Dm644 "$SRC/data/io.github.fakerdoeslinux.SearchLinux.metainfo.xml" \
    "$APPDIR/usr/share/metainfo/io.github.fakerdoeslinux.SearchLinux.metainfo.xml"

cat > "$APPDIR/AppRun" <<'EOF'
#!/usr/bin/env bash
HERE="$(dirname "$(readlink -f "$0")")"
export LD_LIBRARY_PATH="$HERE/usr/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export XDG_DATA_DIRS="$HERE/usr/share${XDG_DATA_DIRS:+:$XDG_DATA_DIRS}"
exec "$HERE/usr/bin/search-browser" "$@"
EOF
chmod +x "$APPDIR/AppRun"

if command -v linuxdeploy >/dev/null 2>&1; then
    linuxdeploy --appdir "$APPDIR" --output appimage
elif command -v appimagetool >/dev/null 2>&1; then
    appimagetool "$APPDIR" "${OUT%.AppDir}.AppImage"
else
    echo "Need linuxdeploy or appimagetool on PATH" >&2
    exit 1
fi
