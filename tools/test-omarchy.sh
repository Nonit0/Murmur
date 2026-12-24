#!/bin/bash
# Exercise the adapters with a private configuration and fake desktop commands.
set -euo pipefail
cd "$(dirname "$0")/.."
dir=$(mktemp -d)
trap 'rm -rf -- "$dir"' EXIT
export XDG_CONFIG_HOME="$dir/config" XDG_RUNTIME_DIR="$dir" HOME="$dir"
export PATH="$dir/bin:$PWD/packaging/omarchy:/usr/bin"
mkdir -p "$dir/bin" "$XDG_CONFIG_HOME/omarchy/defaults"
cat > "$dir/bin/fake" <<'FAKE'
#!/bin/bash
set -eu
tool=${0##*/}
echo "$tool $*" >> "$HOME/log"
selection="$XDG_CONFIG_HOME/omarchy/defaults/dictation"
case "$tool" in
  omarchy-default-dictation) cat "$selection" ;;
  omarchy-dictation-use) echo "$1" > "$selection" ;;
  systemctl)
    case "$2" in
      is-active) [[ -f $HOME/running ]] ;;
      is-enabled) [[ -f $HOME/enabled ]] ;;
      start) touch "$HOME/running" ;;
      enable) [[ -z ${FAIL_ENABLE:-} ]] && touch "$HOME/running" "$HOME/enabled" ;;
      disable) rm -f "$HOME/running" "$HOME/enabled" ;;
    esac ;;
  murmur)
    case "$1" in
      status) [[ -f $HOME/running ]] || exit 1; echo 'Ready, Parakeet, CPU, hold Right Ctrl' ;;
      start|toggle) [[ -f $HOME/running && -z ${FAIL_START:-} ]] ;;
    esac ;;
esac
FAKE
chmod +x "$dir/bin/fake"
for cmd in murmur systemctl omarchy-default-dictation omarchy-dictation-use omarchy-restart-hyprctl omarchy-pkg-drop; do
  ln -s fake "$dir/bin/$cmd"
done
omarchy-dictation-use voxtype
if FAIL_ENABLE=1 omarchy-install-dictation-murmur; then exit 1; fi
[[ $(omarchy-default-dictation) == voxtype && ! -e $XDG_CONFIG_HOME/murmur/omarchy ]]
omarchy-install-dictation-murmur
[[ $(omarchy-default-dictation) == murmur && -f $dir/enabled && -f $XDG_CONFIG_HOME/murmur/omarchy ]]
rm "$dir/running"
omarchy-dictation-murmur stop
[[ ! -e $dir/running ]]
omarchy-dictation-murmur start
omarchy-dictation-murmur toggle
grep -qx 'murmur start' "$dir/log"
grep -qx 'murmur toggle' "$dir/log"
if FAIL_START=1 omarchy-dictation-murmur start; then exit 1; fi
if omarchy-dictation-murmur invalid 2>/dev/null; then exit 1; fi
omarchy-dictation-use hex
touch "$XDG_CONFIG_HOME/murmur/settings.json"
omarchy-remove-dictation-murmur
[[ $(omarchy-default-dictation) == hex && ! -e $dir/enabled && -f $XDG_CONFIG_HOME/murmur/settings.json ]]
echo "ok: Omarchy adapters"
