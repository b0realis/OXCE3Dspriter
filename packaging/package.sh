#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
cd "$(dirname "$0")/.."
platform=$1
case "$platform" in
    linux) build=build/engine/build; deps=$build/portable; suffix=linux-x86_64 ;;
    windows) build=build/engine/build-win64; deps=$build/deps; suffix=windows-x86_64 ;;
    macos) build=build/engine/build-macos; deps=$build/deps; suffix=macos-universal ;;
    *) exit 2 ;;
esac
name=OXCE3Dspriter-1.0.0-$suffix
mkdir -p dist
out=dist/$name
mkdir "$out"
mkdir "$out/licenses"
cp LICENSE README.md "$out/"
cp -R docs "$out/"
data="$out/data"
if [ "$platform" = macos ]; then
    app="$out/OXCE3Dspriter.app"
    c="$app/Contents"
    mkdir -p "$c/MacOS" "$c/Frameworks" "$c/Resources"
    data="$c/Resources/data"
else
    mkdir -p "$out/user/mods" "$out/bin"
fi
mkdir "$data"
cp -R "$build/bin/common" "$build/bin/standard" "$data/"
test -s "$data/common/Spriter/Turrets.png"
test -s "$data/common/Spriter/Atlas.yml"
for part in SDL2/LICENSE.txt sdl12-compat/LICENSE.txt SDL_image/COPYING SDL_mixer/COPYING SDL_mixer/timidity/COPYING SDL_gfx/COPYING libpng/LICENSE libogg/COPYING libvorbis/COPYING; do
    cp "$deps/work/$part" "$out/licenses/$(echo "$part" | tr / -)"
done
if [ "$platform" != macos ]; then cp "$deps/work/zlib/LICENSE" "$out/licenses/zlib-LICENSE"; fi
case "$platform" in
    linux)
        mkdir "$out/lib"
        strip -o "$out/bin/OXCE3Dspriter" "$build/bin/OXCE3Dspriter"
        for lib in libSDL2-2.0.so.0 libSDL-1.2.so.0 libSDL_image-1.2.so.0 libSDL_mixer-1.2.so.0; do
            strip --strip-unneeded -o "$out/lib/$lib" "$deps/prefix/lib/$lib"
        done
        cp packaging/spriter.sh "$out/"
        chmod +x "$out/spriter.sh" "$out/bin/OXCE3Dspriter"
        "$out/spriter.sh" -version | grep 'OXCE3Dspriter 1.0.0'
        (cd dist && tar czf "$name.tar.gz" "$name")
        ;;
    windows)
        cp "$build/bin/OXCE3Dspriter.exe" "$deps/prefix/bin/SDL.dll" "$deps/prefix/bin/SDL2.dll" "$out/bin/"
        "$deps/toolchain/bin/x86_64-w64-mingw32-strip" --strip-unneeded "$out/bin/"*
        cp "$deps/toolchain/LICENSE.TXT" "$out/licenses/llvm-LICENSE.txt"
        cp "$deps/toolchain/x86_64-w64-mingw32/share/mingw32/COPYING.MinGW-w64-runtime.txt" "$out/licenses/"
        cp packaging/spriter.bat "$out/"
        (cd dist && zip -qr "$name.zip" "$name")
        ;;
    macos)
        exe="$c/MacOS/OXCE3Dspriter"
        cp "$build/bin/OXCE3Dspriter" "$exe"
        cp "$deps/prefix/lib/libSDL-1.2.0.dylib" "$deps/prefix/lib/libSDL2-2.0.0.dylib" "$c/Frameworks/"
        cp packaging/spriter.sh "$c/MacOS/spriter"
        cp packaging/Info.plist "$c/"
        chmod 755 "$c/MacOS/"* "$c/Frameworks/"*
        for lib in "$c/Frameworks/"*; do install_name_tool -id "@rpath/$(basename "$lib")" "$lib"; done
        old=$(otool -arch arm64 -L "$exe" | awk '/libSDL-1\.2/ { print $1; exit }')
        [ "$old" = @rpath/libSDL-1.2.0.dylib ] || install_name_tool -change "$old" @rpath/libSDL-1.2.0.dylib "$exe"
        for path in $(otool -l "$exe" | awk '$1=="cmd" && $2=="LC_RPATH" { getline; getline; print $2 }' | sort -u); do
            install_name_tool -delete_rpath "$path" "$exe"
        done
        install_name_tool -add_rpath @executable_path/../Frameworks "$exe"
        codesign --force --sign - "$c/Frameworks/"*.dylib
        strip -S "$exe"
        codesign --force --sign - "$exe"
        codesign --force --sign - "$app"
        codesign --verify --deep --strict "$app"
        "$c/MacOS/spriter" -version | grep 'OXCE3Dspriter 1.0.0'
        lipo "$exe" -verify_arch arm64 x86_64
        ditto --noextattr --norsrc -c -k --keepParent "$out" "$out.zip"
        ;;
esac
