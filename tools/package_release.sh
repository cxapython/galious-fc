#!/bin/sh
# Build all three local packages only after an independent native replay check.
set -eu
fail() { printf 'package_release: %s\n' "$*" >&2; exit 1; }
[ "$#" -eq 1 ] || fail 'usage: tools/package_release.sh /absolute/path/to/user-ROM.nes'
rom=$1
case "$rom" in /*) ;; *) fail 'use an absolute ROM path';; esac
[ -f "$rom" ] || fail 'ROM not found'
root=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd -P)
[ "$(uname -s)-$(uname -m)" = Darwin-arm64 ] || fail 'run on an Apple Silicon Mac'
/usr/bin/xcrun --sdk iphoneos --show-sdk-path >/dev/null || fail 'select full Xcode via DEVELOPER_DIR'
mkdir -p "$root/build" "$root/dist"
evidence=$(mktemp -d "$root/build/release.XXXXXX")
work="$evidence/preflight"
staging=$(mktemp -d "$root/dist/.release.XXXXXX")
trap 'rm -rf "$work" "$staging"' EXIT
trap 'exit 1' HUP INT TERM
printf 'Release evidence: %s\n' "$evidence"
/usr/bin/shasum -a 256 "$rom" > "$evidence/rom-before.sha256"
cmake -S "$root" -B "$work" -G 'Unix Makefiles' \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 \
    -DGALIOUS_USE_SYSTEM_SDL2=OFF -DSDL_VULKAN=OFF -DBUILD_TESTING=ON \
    "-DGALIOUS_TEST_ROM=$rom" "-DPython3_EXECUTABLE=${GALIOUS_PYTHON:-/usr/bin/python3}" \
    > "$evidence/cmake.log" 2>&1 || fail 'preflight configure failed'
cmake --build "$work" -j "$(/usr/sbin/sysctl -n hw.logicalcpu)" > "$evidence/build.log" 2>&1 || fail 'preflight build failed'
ctest --test-dir "$work" --output-on-failure > "$evidence/ctest.log" 2>&1 || fail 'CTest failed'
grep '100% tests passed' "$evidence/ctest.log"
tape="$root/tests/fc_native_campaign.inputs"
for side in a b; do
    "$work/galious_fc_route_solver" "$rom" "$evidence/$side" "$tape" \
        > "$evidence/replay-$side.log" 2>&1 || fail "release replay $side failed"
done
cmp "$evidence/a/ticks.txt" "$evidence/b/ticks.txt" || fail 'two runs diverged'
cmp "$evidence/a/replay-a.fc1" "$evidence/b/replay-a.fc1" || fail 'save output diverged'
cmp "$evidence/replay-a.log" "$evidence/replay-b.log" || fail 'route coverage diverged'
cat "$evidence/replay-a.log"

# Keep the last complete release in dist intact if any build or check fails.
GALIOUS_TEST_ROM="$rom" GALIOUS_DIST_DIR="$staging" "$root/tools/package_dmg.sh" > "$evidence/dmg.log" 2>&1 &
dmg_pid=$!
GALIOUS_DIST_DIR="$staging" "$root/tools/package_ipa.sh" > "$evidence/ipa.log" 2>&1 &
ipa_pid=$!
GALIOUS_DIST_DIR="$staging" "$root/tools/package_bundled_ipa.sh" "$rom" > "$evidence/bundled.log" 2>&1 &
bundled_pid=$!
ok=1
wait "$dmg_pid" || ok=0
wait "$ipa_pid" || ok=0
wait "$bundled_pid" || ok=0
[ "$ok" -eq 1 ] || fail 'one or more packagers failed; see the evidence directory'
/usr/bin/shasum -a 256 -c "$evidence/rom-before.sha256" > "$evidence/rom-after.log" || fail 'ROM digest changed'
(
    cd "$staging"
    /usr/bin/shasum -a 256 -c SHA-256SUMS
    for sums in ./*.ipa.sha256; do /usr/bin/shasum -a 256 -c "$sums"; done
)
for file in "$staging"/*; do /bin/mv -f "$file" "$root/dist/"; done
printf 'Artifacts written under %s/dist\n' "$root"
