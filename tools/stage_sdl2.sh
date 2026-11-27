#!/bin/sh
# Explicit dependency setup; CMake itself never fetches anything.
set -eu
root=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
version=2.32.10
name=SDL2-$version.tar.gz
sha=5f5993c530f084535c65a6879e9b26ad441169b3e25d789d83287040a9ca5165
dest="$root/third_party/SDL2"
if [ -e "$dest" ] || [ -L "$dest" ]; then
    printf 'SDL2 source directory already exists: %s\n' "$dest" >&2
    exit 1
fi
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
if [ "$#" -eq 0 ]; then
    curl -fLSs --retry 2 "https://github.com/libsdl-org/SDL/releases/download/release-$version/$name" -o "$tmp/$name"
elif [ "$#" -eq 1 ]; then
    cp -- "$1" "$tmp/$name"
else
    printf 'Usage: %s [upstream .tar.gz path]\n' "$0" >&2
    exit 2
fi
(cd "$tmp" && printf '%s  %s\n' "$sha" "$name" | shasum -a 256 -c)
tar -xzf "$tmp/$name" -C "$tmp"
mkdir -p "$root/third_party"
mv -n "$tmp/SDL2-$version" "$dest"
[ ! -e "$tmp/SDL2-$version" ] || exit 1
printf 'Staged SDL2 %s at %s\n' "$version" "$dest"
