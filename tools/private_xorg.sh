#!/bin/bash
# Runs a command on a throwaway X server in memory. It never sees the desktop session that started it.
#
#	tools/private_xorg.sh blood test -k x11
#	X_LAYOUT=es X_DPI=144 tools/private_xorg.sh blood test -k x11
set -euo pipefail
dir=$(mktemp -d /tmp/murmur-xorg.XXXXXX)
chmod 700 "$dir"
unset WAYLAND_DISPLAY DISPLAY HYPRLAND_INSTANCE_SIGNATURE DBUS_SESSION_BUS_ADDRESS
export XDG_RUNTIME_DIR=$dir XAUTHORITY=$dir/cookie XDG_SESSION_TYPE=x11
cookie=$(mcookie)
xauth -q -f "$dir/server" add :0 . "$cookie" 2> /dev/null
Xvfb -displayfd 3 -auth "$dir/server" -screen 0 "${X_SCREEN:-1280x720}x24" -noreset 3> "$dir/number" 2> "$dir/xorg.log" &
server=$!
cleanup() {
	kill "$server" 2> /dev/null || true
	wait "$server" 2> /dev/null || true
	rm -rf -- "$dir"
}
trap cleanup EXIT
for _ in $(seq 100); do
	[ -s "$dir/number" ] && break
	sleep 0.05
done
[ -s "$dir/number" ] || { cat "$dir/xorg.log" >&2; exit 1; }
DISPLAY=:$(cat "$dir/number")
export DISPLAY MURMUR_TEST_X11=$DISPLAY
xauth -q -f "$XAUTHORITY" add "$DISPLAY" . "$cookie" 2> /dev/null
setxkbmap "${X_LAYOUT:-us}" 2> /dev/null
if [ -n "${X_DPI:-}" ]; then echo "Xft.dpi: $X_DPI" | xrdb -merge -; fi
"$@"
