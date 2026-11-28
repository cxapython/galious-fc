#!/bin/sh
# Build and package the unsigned iPhoneOS application, not a simulator slice.
set -eu
fail() { printf 'package_ipa: %s\n' "$*" >&2; exit 1; }
root=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd -P)
build="$root/build/ios-device"
dist=${GALIOUS_DIST_DIR:-"$root/dist"}
sdl="$root/third_party/SDL2"
[ "$(uname -s)-$(uname -m)" = Darwin-arm64 ] || fail 'run on an Apple Silicon Mac'
/usr/bin/xcrun --sdk iphoneos --show-sdk-path >/dev/null || fail 'select full Xcode via DEVELOPER_DIR'
[ -f "$sdl/CMakeLists.txt" ] || fail 'vendored SDL2 is missing'
cmake -S "$root" -B "$build" -G Xcode -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphoneos \
    -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=16.0 \
    -DGALIOUS_USE_SYSTEM_SDL2=OFF "-DGALIOUS_SDL2_SOURCE_DIR=$sdl" \
    -DGALIOUS_IOS_BUNDLED_MEDIA= -DBUILD_TESTING=OFF -DCMAKE_XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED=NO
cmake --build "$build" --config Release --target GaliousFC -j "$(/usr/sbin/sysctl -n hw.logicalcpu)"
app="$build/Release-iphoneos/GaliousFC.app"
bin="$app/GaliousFC"
plist="$app/Info.plist"
[ "$(/usr/bin/lipo -archs "$bin")" = arm64 ] || fail 'expected exactly arm64'
/usr/bin/xcrun vtool -show-build "$bin" | grep -E '^[[:space:]]+platform IOS$' || fail 'not an iPhoneOS executable'
[ "$(/usr/bin/plutil -extract CFBundleSupportedPlatforms.0 raw -o - "$plist")" = iPhoneOS ] || fail 'wrong bundle platform'
[ "$(/usr/bin/plutil -extract CFBundleIdentifier raw -o - "$plist")" = local.galiousfc ] || fail 'wrong bundle identifier'
[ "$(/usr/bin/plutil -extract CFBundleExecutable raw -o - "$plist")" = GaliousFC ] || fail 'wrong bundle executable'
version=$(/usr/bin/plutil -extract CFBundleShortVersionString raw -o - "$plist")
case "$version" in ''|*[!0-9.]*) fail 'bad bundle version';; esac
mkdir -p "$dist"
staging=$(mktemp -d "$dist/.ipa.XXXXXX")
trap 'rm -rf "$staging"' EXIT
trap 'exit 1' HUP INT TERM
/usr/bin/otool -l "$bin" > "$staging/load-commands"
if grep -Eq 'cmd LC_(CODE_SIGNATURE|RPATH)' "$staging/load-commands"; then fail 'unexpected code signature or RPATH'; fi
/usr/bin/otool -L "$bin" > "$staging/deps"
cat "$staging/deps"
awk 'NR > 1 && $1 !~ /^\/usr\/lib\// && $1 !~ /^\/System\/Library\// { bad=1 } END { exit bad }' "$staging/deps" ||
    fail 'non-system dynamic dependency'
if /usr/bin/codesign -d "$app" >/dev/null 2>&1; then fail 'bundle is signed'; fi
(cd "$app" && find . ! -type d -print | LC_ALL=C sort) > "$staging/actual"
# Xcode emits PkgInfo in addition to the plist, executable and three notices.
cat > "$staging/allowed" <<'LIST'
./GaliousFC
./Info.plist
./Notices/SDL2/HIDAPI/LICENSE-bsd.txt
./Notices/SDL2/LICENSE.txt
./Notices/SDL2/yuv2rgb/LICENSE
./PkgInfo
LIST
diff -u "$staging/allowed" "$staging/actual" || fail 'unexpected app payload (or missing notice)'
[ -z "$(find "$app" -type l -print)" ] || fail 'unexpected app symlink'
cmp "$sdl/LICENSE.txt" "$app/Notices/SDL2/LICENSE.txt"
cmp "$sdl/src/hidapi/LICENSE-bsd.txt" "$app/Notices/SDL2/HIDAPI/LICENSE-bsd.txt"
cmp "$sdl/src/video/yuv2rgb/LICENSE" "$app/Notices/SDL2/yuv2rgb/LICENSE"
name="GaliousFC-$version-ios-arm64-unsigned.ipa"
mkdir "$staging/Payload"
/usr/bin/ditto --norsrc --noqtn "$app" "$staging/Payload/GaliousFC.app"
(cd "$staging"
    /usr/bin/zip -qXr "$name" Payload
    /usr/bin/unzip -tq "$name"
    /usr/bin/shasum -a 256 "$name" > "$name.sha256"
    /usr/bin/shasum -a 256 -c "$name.sha256"
)
mv -f "$staging/$name" "$dist/$name"
mv -f "$staging/$name.sha256" "$dist/$name.sha256"
/usr/bin/stat -f '%N: %z bytes' "$dist/$name"
cat "$dist/$name.sha256"
