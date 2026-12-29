#!/bin/bash
# Build the Debian package from the release archive. Run tools/package-arch.sh first.
set -euo pipefail
cd "$(dirname "$0")/.."
version=$(sed -n 's/^    version: "\(.*\)"/\1/p' package.blood)
name=murmur-v$version-linux-x86_64
# Without a version in its name, the link to the latest package never changes.
deb=murmur-dictation_amd64.deb
stage=$(mktemp -d)
trap 'rm -rf -- "$stage"' EXIT
tar -xzf "dist/$name.tar.gz" -C "$stage"
from=$stage/$name
root=$stage/root
docs=$root/usr/share/doc/murmur-dictation
install -Dm755 -t "$root/usr/bin" "$from/murmur"
install -Dm644 -t "$root/usr/lib/systemd/user" "$from/murmur.service"
install -Dm644 -t "$root/usr/share/applications" "$from/io.github.mattmartinez.Murmur.desktop"
install -Dm644 -t "$root/usr/share/icons/hicolor/scalable/apps" "$from/murmur.svg"
install -Dm644 -t "$docs" "$from"/*-OFL.txt
install -Dm644 "$from/LICENSE" "$docs/copyright"
# Every desktop runs this entry at login. Enabling the service is not enough, because Xfce, LXQt, Cinnamon, MATE, and Budgie
# never reach graphical-session.target.
entry=/etc/xdg/autostart/io.github.mattmartinez.Murmur.desktop
install -Dm644 /dev/stdin "$root$entry" <<'ENTRY'
[Desktop Entry]
Type=Application
Name=Murmur
Comment=Hold a key and speak to type
Icon=murmur
TryExec=/usr/bin/murmur
Exec=systemctl --user start murmur.service
ENTRY
mkdir "$stage/control"
echo "$entry" > "$stage/control/conffiles"
install -m755 /dev/stdin "$stage/control/preinst" <<'PREINST'
#!/bin/sh
if ! grep -qw avx2 /proc/cpuinfo; then
	echo "Murmur cannot run here, because this processor has no AVX2." >&2
	exit 1
fi
PREINST
cat > "$stage/control/control" <<CONTROL
Package: murmur-dictation
Version: $version
Architecture: amd64
Maintainer: mattmartinez <contact@mattkm.com>
Installed-Size: $(du -sk "$root" | cut -f1)
Depends: libc6 (>= 2.36), pipewire (>= 1.0), wireplumber
Section: sound
Priority: optional
Homepage: https://github.com/mattmartinez/Murmur
Description: Background dictation that runs on your computer
 Hold a key, speak, and release. The text appears at your cursor. Neither
 audio nor text leaves the computer.
CONTROL
pack() {
  tar --sort=name --mtime="@${SOURCE_DATE_EPOCH:-0}" --owner=0 --group=0 --numeric-owner "$@"
}
pack -C "$stage/control" -czf "$stage/control.tar.gz" .
pack -C "$root" -cJf "$stage/data.tar.xz" .
echo 2.0 > "$stage/debian-binary"
rm -f -- "dist/$deb"
ar rcD "dist/$deb" "$stage/debian-binary" "$stage/control.tar.gz" "$stage/data.tar.xz"
cd dist
sed -i "/ $deb\$/d" SHA256SUMS.txt
sha256sum "$deb" >> SHA256SUMS.txt
cat SHA256SUMS.txt
