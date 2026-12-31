#!/bin/bash
# Baut das AppImage zum Weitergeben: Einrichtungsprogramm, Quellen und Python. Ohne Disc, ohne Spielcode.
#   tools/setup-appimage.sh            -> dist/Frontschweine-Setup-x86_64.AppImage
# Braucht git, curl, unzip, make und einen Klon mit recomp-ui. Lädt die Werkzeuge nach .cache/ (rund 3,5 GB).
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")/.."
cache=${FRONTSCHWEINE_CACHE:-$PWD/.cache}
mkdir -p "$cache/tmp" dist
export TMPDIR="$cache/tmp"

hole() {  # url datei sha256
    [ -f "$2" ] && echo "$3  $2" | sha256sum -c --quiet 2>/dev/null && return
    curl -fL --retry 3 -o "$2" "$1"
    echo "$3  $2" | sha256sum -c --quiet
}

# Compiler und SDL3 aus demselben Paket, das später beim Spieler baut
pack=${FRONTSCHWEINE_PACK:-$cache/cmake-clang-v1-1.0.14}
if [ ! -x "$pack/bin/clang" ]; then
    hole https://github.com/RetroPortingToolKit/RetroPorting-Toolchains/releases/download/v1.0.14/cmake-clang-v1-linux-x64.zip \
        "$cache/pack.zip" 597c8d343a3cf02ba6f6b2ae7cf6fe2fef125dde8feff62a144e8dd3da3d484e
    mkdir -p "$pack"
    unzip -q -o "$cache/pack.zip" -d "$pack"
    rm "$cache/pack.zip"
fi
# derselbe Python-Stand wie im Overlay-Werkzeug des Frameworks
python=$cache/python.tar.gz
read -r url sha < <(python3 - <<'PY'
import sys
sys.path.insert(0, "psxrecomp/tools")
import release_stage
p = release_stage.TOOLCHAIN_PINS["linux"]
print(p["python_url"], p["python_sha256"])
PY
)
hole "$url" "$python" "$sha"
hole https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage \
    "$cache/appimagetool.AppImage" ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0
chmod +x "$cache/appimagetool.AppImage"

"$pack/bin/cmake" -S setup -B "$cache/setup-build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_MAKE_PROGRAM="$pack/bin/ninja" -DCMAKE_C_COMPILER="$pack/bin/clang" -DCMAKE_CXX_COMPILER="$pack/bin/clang++" \
    -DCMAKE_SYSROOT="$pack/sysroot" -DSDL3_DIR="$pack/deps/lib/cmake/SDL3" > "$cache/setup-build.log"
"$pack/bin/cmake" --build "$cache/setup-build" >> "$cache/setup-build.log" || { tail -30 "$cache/setup-build.log"; exit 1; }

app=$cache/AppDir
rm -rf "$app"
mkdir -p "$app/quelle" "$app/bin"
# nur was in git liegt: so kann nichts aus einer Disc hineingeraten
git ls-files -z --recurse-submodules | grep -zvE '^(\.github|menu/tests|setup|psxrecomp/(tests|docs))/' |
    tar --null -T - -cf - | tar -C "$app/quelle" -xf -
tar -C "$app" -xzf "$python"
cp "$(readlink -f "$(command -v make)")" "$app/bin/make"
cp "$cache/setup-build/setup" setup/install.py setup/AppRun "$app/"
chmod +x "$app/AppRun" "$app/setup"
echo "$(cat VERSION)-$(git rev-parse --short HEAD)$(git diff --quiet HEAD -- . || date +-%s)" > "$app/stand"
cp assets/psxrecomp.png "$app/frontschweine.png"
printf '[Desktop Entry]\nType=Application\nName=Frontschweine\nExec=AppRun\nIcon=frontschweine\nCategories=Game;\n' > "$app/frontschweine.desktop"

out=dist/Frontschweine-Setup-x86_64.AppImage
rm -f "$out"
ARCH=x86_64 "$cache/appimagetool.AppImage" --appimage-extract-and-run "$app" "$out" > "$cache/appimage.log" 2>&1 || { tail "$cache/appimage.log"; exit 1; }
rm -rf "$app"
echo "Fertig: $PWD/$out ($(du -h "$out" | cut -f1))"
