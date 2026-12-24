#!/bin/bash
# Test the packaged daemon and Omarchy dispatcher inside disposable PipeWire and Sway sessions.
set -euo pipefail
cd "$(dirname "$0")/.."

if [[ ${1:-} != --inside ]]; then
  dir=$(mktemp -d)
  trap 'rm -rf -- "$dir"' EXIT
  archive=(dist/arch/murmur-dictation-bin-*-x86_64.pkg.tar.zst)
  [[ ${#archive[@]} == 1 && -f ${archive[0]} ]] || { echo "Build one package with tools/package-arch.sh first." >&2; exit 1; }
  bsdtar -xf "${archive[0]}" -C "$dir"
  model="${XDG_DATA_HOME:-$HOME/.local/share}/murmur/models/ggml-parakeet-tdt-0.6b-v3-q8_0.bin"
  [[ -f $model ]] || { echo "Select Parakeet in Murmur to download the test model first." >&2; exit 1; }
  tools/private_pipewire.sh tools/headless_sway.sh "$0" --inside "$dir" "$model"
  exit 0
fi

[[ ${MURMUR_TEST_SWAY:?} == "$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY" && -S ${MURMUR_TEST_PIPEWIRE:?} ]]
export HOME="$XDG_RUNTIME_DIR" XDG_CONFIG_HOME="$XDG_RUNTIME_DIR/user-config"
export XDG_DATA_HOME="$XDG_RUNTIME_DIR/share" XDG_CACHE_HOME="$XDG_RUNTIME_DIR/cache"
export PATH="$2/usr/bin:$PATH" PIPEWIRE_REMOTE="$MURMUR_TEST_PIPEWIRE" MURMUR_SOURCE=murmur-quiet-mic
mkdir -p "$XDG_CONFIG_HOME/murmur" "$XDG_DATA_HOME/murmur/models"
cp --reflink=auto "$3" "$XDG_DATA_HOME/murmur/models/"
omarchy-dictation-use murmur
touch "$XDG_CONFIG_HOME/murmur/omarchy"
murmur stop
murmur daemon &
pid=$!
trap 'kill "$pid" 2>/dev/null || true' EXIT
for ((i=0; i<200; i++)); do
  if status=$(murmur status 2>/dev/null) && [[ $status == Ready* ]]; then break; fi
  sleep 0.1
done
[[ $status == 'Ready, Parakeet,'*'hold Right Ctrl' ]]
omarchy-dictation start
sleep 0.6
[[ $(murmur status) == 'Listening,'* ]]
omarchy-dictation stop
sleep 0.7
[[ $(murmur status) == 'Ready,'* ]]
omarchy-dictation toggle
[[ $(murmur status) == 'Listening,'* ]]
murmur cancel
[[ $(murmur status) == 'Ready,'* ]]
murmur open
murmur hide
murmur quit
wait "$pid"
trap - EXIT
omarchy-dictation-use hex
murmur daemon
[[ ! -S $XDG_RUNTIME_DIR/murmur.sock ]]
echo "ok: packaged Murmur with Omarchy, Sway, and PipeWire"
