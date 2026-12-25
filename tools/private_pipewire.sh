#!/bin/bash
# Runs a command against a throwaway PipeWire and WirePlumber. They never open a sound card or see the desktop session.
#
#	tools/private_pipewire.sh blood test -k live
#
# murmur-test-mic hears a 440 Hz tone at full scale. murmur-quiet-mic, the default, hears silence.
#
# PW_TEST_RATE sets the graph rate. PW_TEST_CHANNELS sets the channels of the tone, such as "FL FR".
# PW_TEST_RELIABLE=true gives the link one IO slot instead of two. PW_TEST_DSP=false makes WirePlumber ask for 16 kHz
# instead of the graph rate. PW_TEST_LOG names a directory that receives the logs.
#
# On PipeWire 1.0 the tone can stop its own timer while the machine is busy, and then stays silent for every client. Run
# the command again when that happens.
set -euo pipefail
dir=$(mktemp -d "${XDG_RUNTIME_DIR:?}/murmur-pipewire.XXXXXX")
unset PIPEWIRE_REMOTE PIPEWIRE_RUNTIME_DIR DBUS_SESSION_BUS_ADDRESS WAYLAND_DISPLAY DISPLAY PULSE_SERVER
export XDG_RUNTIME_DIR=$dir XDG_STATE_HOME=$dir/state XDG_CONFIG_HOME=$dir/config
mkdir -p "$dir/state" "$dir/config/pipewire/pipewire.conf.d" "$dir/config/wireplumber/wireplumber.conf.d" "$dir"/config/wireplumber/{main,policy,bluetooth}.lua.d
cat > "$dir/config/pipewire/pipewire.conf.d/test.conf" <<CONF
context.properties = {
	module.jackdbus-detect = false
	module.x11.bell = false
	module.portal = false
	module.rt = false
	default.clock.rate = ${PW_TEST_RATE:-48000}
}
context.spa-libs = {
	audiotestsrc = audiotestsrc/libspa-audiotestsrc
}
context.objects = [
	{ factory = adapter args = {
		factory.name = audiotestsrc
		node.name = murmur-test-mic
		media.class = Audio/Source
		node.driver = true
		node.reliable = ${PW_TEST_RELIABLE:-false}
		priority.driver = 30000
		priority.session = 100
		audio.channels = $(wc -w <<< "${PW_TEST_CHANNELS:-MONO}")
		audio.position = [ ${PW_TEST_CHANNELS:-MONO} ]
	} }
	{ factory = adapter args = {
		factory.name = support.null-audio-sink
		node.name = murmur-quiet-mic
		media.class = Audio/Source/Virtual
		audio.position = [ MONO ]
		priority.session = 2000
	} }
]
CONF
cat > "$dir/config/wireplumber/wireplumber.conf.d/test.conf" <<CONF
wireplumber.settings = {
	node.features.audio.no-dsp = $([ "${PW_TEST_DSP:-true}" = true ] && echo false || echo true)
}
CONF
cat > "$dir/config/wireplumber/policy.lua.d/80-test.lua" <<CONF
default_policy.policy["audio.no-dsp"] = $([ "${PW_TEST_DSP:-true}" = true ] && echo false || echo true)
CONF
cat > "$dir/config/wireplumber/main.lua.d/80-test.lua" <<CONF
alsa_monitor.enabled = false
v4l2_monitor.enabled = false
libcamera_monitor.enabled = false
default_access.properties["enable-flatpak-portal"] = false
CONF
echo 'bluez_monitor.enabled = false' > "$dir/config/wireplumber/bluetooth.lua.d/80-test.lua"
# WirePlumber 0.4 has no profiles. The files above keep it off the hardware.
policy=(-p policy)
wireplumber --help | grep -q -- --profile || policy=()
pids=()
cleanup() {
	for pid in "${pids[@]}"; do kill "$pid" 2> /dev/null || true; done
	wait 2> /dev/null || true
	if [ -n "${PW_TEST_LOG:-}" ]; then cp "$dir"/*.log "$PW_TEST_LOG"; fi
	rm -rf -- "$dir"
}
trap cleanup EXIT
pipewire > "$dir/pipewire.log" 2>&1 &
pids+=($!)
for _ in $(seq 100); do
	[ -S "$dir/pipewire-0" ] && break
	sleep 0.05
done
wireplumber "${policy[@]}" > "$dir/wireplumber.log" 2>&1 &
pids+=($!)
ready=
for _ in $(seq 100); do
	if pw-link -o 2> /dev/null | grep -q '^murmur-test-mic:'; then
		ready=yes
		break
	fi
	sleep 0.05
done
[ -n "$ready" ] || { cat "$dir"/*.log >&2; exit 1; }
export MURMUR_TEST_PIPEWIRE=$dir/pipewire-0
"$@"
