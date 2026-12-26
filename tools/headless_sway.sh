#!/bin/bash
# Runs a command inside a throwaway headless sway. It never sees the desktop session that started it.
#
#	tools/headless_sway.sh blood test -k live
set -euo pipefail
dir=$(mktemp -d /tmp/murmur-sway.XXXXXX)
chmod 700 "$dir"
unset WAYLAND_DISPLAY DISPLAY SWAYSOCK HYPRLAND_INSTANCE_SIGNATURE DBUS_SESSION_BUS_ADDRESS
export XDG_RUNTIME_DIR=$dir
cat > "$dir/config" <<EOF
xwayland disable
output HEADLESS-1 resolution 1280x720 position 0 0 scale ${SWAY_SCALE:-1}
input type:keyboard repeat_delay 200
input type:keyboard repeat_rate 40
exec echo \$SWAYSOCK > $dir/sock && echo \$WAYLAND_DISPLAY > $dir/display
EOF
WLR_BACKENDS=headless WLR_RENDERER=pixman WLR_LIBINPUT_NO_DEVICES=1 sway -c "$dir/config" > "$dir/sway.log" 2>&1 &
sway=$!
cleanup() {
	kill "$sway" 2> /dev/null || true
	wait "$sway" 2> /dev/null || true
	rm -rf -- "$dir"
}
trap cleanup EXIT
for _ in $(seq 100); do
	[ -s "$dir/display" ] && break
	sleep 0.05
done
[ -s "$dir/display" ] || { cat "$dir/sway.log" >&2; exit 1; }
SWAYSOCK=$(cat "$dir/sock")
MURMUR_TEST_SWAY=$dir/$(cat "$dir/display")
WAYLAND_DISPLAY=$(cat "$dir/display")
export SWAYSOCK MURMUR_TEST_SWAY WAYLAND_DISPLAY
# Only one window has the keyboard at a time, so the tests take turns.
export BLOOD_JOBS=1
"$@"
