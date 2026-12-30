#!/bin/bash
# Build the release archive and pin the Arch recipe to those exact bytes.
set -euo pipefail
cd "$(dirname "$0")/.."
version=$(sed -n 's/^    version: "\(.*\)"/\1/p' package.blood)
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
name=murmur-v$version-linux-x86_64
mkdir -p dist/arch
stage=$(mktemp -d)
trap 'rm -rf -- "$stage"' EXIT
mkdir "$stage/$name"
blood build --release -o "$stage/$name/murmur"
glibc=$(readelf --version-info "$stage/$name/murmur" | grep -oP 'GLIBC_\K[0-9.]+' | sort -V | tail -1)
if [ "$(printf '%s\n' "$glibc" 2.36 | sort -V | tail -1)" != 2.36 ]; then
  echo "this build needs glibc $glibc, and a release may need 2.36 at most" >&2
  exit 1
fi
echo "==> newest glibc version it asks for: $glibc"
install -m644 LICENSE assets/fonts/*-OFL.txt packaging/murmur.service packaging/*.desktop "$stage/$name/"
install -m644 assets/art/drop.svg "$stage/$name/murmur.svg"
install -Dm755 -t "$stage/$name/omarchy" packaging/omarchy/omarchy-*
tar --sort=name --mtime="@${SOURCE_DATE_EPOCH:-0}" --owner=0 --group=0 --numeric-owner \
  -C "$stage" -czf "dist/$name.tar.gz" "$name"
cd dist
sha256sum "$name.tar.gz" > SHA256SUMS.txt
sed -e "s/@VERSION@/$version/" -e "s/@SHA256@/$(cut -d' ' -f1 SHA256SUMS.txt)/" \
  ../packaging/arch/PKGBUILD.in > arch/PKGBUILD
export SRCDEST="$PWD"
cd arch
makepkg --printsrcinfo > .SRCINFO
makepkg --cleanbuild --force --clean
