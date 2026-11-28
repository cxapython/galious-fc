#!/bin/sh
# Produce the local (ad-hoc signed, not notarized) Apple Silicon install candidate.
set -eu
fail() { printf 'package_dmg: %s\n' "$*" >&2; exit 1; }
root=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd -P)
sdl="$root/third_party/SDL2"
dist=${GALIOUS_DIST_DIR:-"$root/dist"}
[ "$(uname -s)-$(uname -m)" = Darwin-arm64 ] || fail 'run on an Apple Silicon Mac'
[ -f "$sdl/CMakeLists.txt" ] && [ -f "$sdl/LICENSE.txt" ] || fail 'vendored SDL2 is missing'
python=${GALIOUS_PYTHON:-/usr/bin/python3}
"$python" -c 'import sys; sys.exit(sys.version_info < (3,9))' || fail 'set GALIOUS_PYTHON to a Python 3.9+ executable'
mkdir -p "$root/build" "$dist"
work=$(mktemp -d "$root/build/m4.XXXXXX")
publish=''
cleanup() {
    rm -rf "$work"
    if [ -n "$publish" ]; then rm -rf "$publish"; fi
}
trap cleanup EXIT
trap 'exit 1' HUP INT TERM
publish=$(mktemp -d "$dist/.m4.XXXXXX")

cmake -S "$root" -B "$work/build" -G 'Unix Makefiles' \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 \
    -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 -DBUILD_TESTING=ON \
    -DGALIOUS_USE_SYSTEM_SDL2=OFF "-DGALIOUS_SDL2_SOURCE_DIR=$sdl" \
    "-DPython3_EXECUTABLE=$python" -DSDL_VULKAN=OFF \
    "-DGALIOUS_TEST_ROM=${GALIOUS_TEST_ROM:-}"
/usr/bin/make -C "$work/build" -j "$(/usr/sbin/sysctl -n hw.logicalcpu)"
ctest --test-dir "$work/build" --output-on-failure --verbose
app="$work/build/GaliousFC.app"
bin="$app/Contents/MacOS/GaliousFC"
plist="$app/Contents/Info.plist"
[ "$(/usr/bin/lipo -archs "$bin")" = arm64 ] || fail 'expected a thin arm64 executable'
[ -f "$work/build/sdl2/libSDL2.a" ] &&
    grep -Eq '(^|[[:space:]])sdl2/libSDL2\.a([[:space:]]|$)' "$work/build/CMakeFiles/GaliousFC.dir/link.txt" ||
    fail 'app link line did not use the vendored SDL2 static archive'
/usr/bin/otool -L "$bin" > "$work/deps"
cat "$work/deps"
awk 'NR > 1 && $1 !~ /^\/usr\/lib\// && $1 !~ /^\/System\/Library\// { bad=1 } END { exit bad }' "$work/deps" ||
    fail 'found a non-system runtime dependency'
/usr/bin/otool -l "$bin" > "$work/load-commands"
if grep -q 'cmd LC_RPATH' "$work/load-commands"; then fail 'unexpected LC_RPATH'; fi

# Bundle only the executable, metadata, and sealed third-party notices.
(cd "$app" && find . ! -type d -print | LC_ALL=C sort) > "$work/actual"
cat > "$work/allowed" <<'LIST'
./Contents/Info.plist
./Contents/MacOS/GaliousFC
./Contents/Resources/Notices/SDL2/HIDAPI/LICENSE-bsd.txt
./Contents/Resources/Notices/SDL2/LICENSE.txt
./Contents/Resources/Notices/SDL2/yuv2rgb/LICENSE
./Contents/_CodeSignature/CodeResources
LIST
diff -u "$work/allowed" "$work/actual" || fail 'unexpected bundle payload'
[ -z "$(find "$app" -type l -print)" ] || fail 'unexpected bundle symlink'
notices="$app/Contents/Resources/Notices/SDL2"
cmp "$sdl/LICENSE.txt" "$notices/LICENSE.txt"
cmp "$sdl/src/hidapi/LICENSE-bsd.txt" "$notices/HIDAPI/LICENSE-bsd.txt"
cmp "$sdl/src/video/yuv2rgb/LICENSE" "$notices/yuv2rgb/LICENSE"
/usr/bin/codesign --verify --deep --strict --verbose=2 "$app"
version=$(/usr/bin/plutil -extract CFBundleShortVersionString raw -o - "$plist")
case "$version" in ''|*[!0-9.]*) fail 'invalid bundle version for image name';; esac
name="GaliousFC-$version-arm64.dmg"
mkdir "$work/staging"
/usr/bin/ditto "$app" "$work/staging/GaliousFC.app"
/usr/bin/codesign --verify --deep --strict "$work/staging/GaliousFC.app"
ln -s /Applications "$work/staging/Applications"
/usr/bin/hdiutil create -srcfolder "$work/staging" -volname 'Galious FC' -fs HFS+ -format UDZO "$publish/$name"
/usr/bin/hdiutil verify "$publish/$name"
(cd "$publish" && /usr/bin/shasum -a 256 "$name" > SHA-256SUMS && /usr/bin/shasum -a 256 -c SHA-256SUMS)
mv -f "$publish/$name" "$dist/$name"
mv -f "$publish/SHA-256SUMS" "$dist/SHA-256SUMS"
/usr/bin/stat -f '%N: %z bytes' "$dist/$name"
cat "$dist/SHA-256SUMS"
