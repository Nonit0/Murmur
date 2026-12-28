#!/bin/bash
# Times what happens between letting go of the key and the finished text, with the real program in a hidden desktop.
#
#	tools/bench.sh SPEECH.wav [MODEL] [GPU]
#
# MODEL is whisper-large-v3, parakeet, or whisper-small, and GPU is auto, cpu, or a PCI address. The model must be
# downloaded already. BENCH_RUNS sets the number of dictations. MURMUR names another program to time.
set -euo pipefail

if [[ ${1:-} != --inside ]]; then
	[[ -f ${1:-} ]] || { sed -n '2,7s/^# \{0,1\}//p' "$0" >&2; exit 2; }
	here=$(realpath "$(dirname "$0")")
	export BENCH_MODELS="${XDG_DATA_HOME:-$HOME/.local/share}/murmur/models" XDG_CACHE_HOME="${XDG_CACHE_HOME:-$HOME/.cache}"
	MURMUR=$(realpath "${MURMUR:-$here/../murmur}")
	export MURMUR
	exec "$here/private_pipewire.sh" "$here/headless_sway.sh" "$(realpath "$0")" --inside "$(realpath "$1")" "${2:-whisper-large-v3}" "${3:-auto}"
fi

speech=$2 dir=$XDG_RUNTIME_DIR runs=${BENCH_RUNS:-5}
export PIPEWIRE_REMOTE=$MURMUR_TEST_PIPEWIRE MURMUR_SOURCE=murmur-quiet-mic MURMUR_DEBUG=1
export XDG_CONFIG_HOME=$dir/settings XDG_DATA_HOME=$dir/data
mkdir -p "$XDG_CONFIG_HOME/murmur" "$XDG_DATA_HOME/murmur"
ln -s "$BENCH_MODELS" "$XDG_DATA_HOME/murmur/models"
jq -n --arg model "$3" --arg gpu "$4" '{$model, $gpu}' > "$XDG_CONFIG_HOME/murmur/settings.json"

foot sh -c "stty -echo -icanon -isig -icrnl -ixon; exec cat > $dir/typed" 2> "$dir/foot.log" &
"$MURMUR" daemon 2>&1 | while IFS= read -r line; do echo "${EPOCHREALTIME/./} $line"; done > "$dir/log" &
trap '"$MURMUR" quit || true; kill %1 2> /dev/null || true' EXIT

logged() { grep -c " murmur: $1" "$dir/log" || true; }
until_logged() {
	for ((n = 0; n < 1200; n++)); do
		(($(logged "$1") >= $2)) && return
		"$MURMUR" status > /dev/null 2>&1 || ((n < 40)) || break
		sleep 0.05
	done
	cat "$dir/log" >&2
	exit 1
}
until_logged "model answered" 1
"$MURMUR" status

for ((run = 1; run <= runs; run++)); do
	"$MURMUR" start > /dev/null
	pw-play --target 0 "$speech" &
	player=$!
	until out=$(pw-link -o | grep -m1 '^pw-play:'); do sleep 0.01; done
	pw-link "$out" murmur-quiet-mic:input_MONO
	wait "$player"
	"$MURMUR" stop > /dev/null
	until_logged "typed" "$run"
	sleep 0.2
done

# The program logs the time since release with the last letter, which dates the release itself. The engine may finish
# before the microphone does, so the text is ready at the later of the two.
awk '
	/ murmur: captured / { ready = $1 }
	/ murmur: transcribed / { ready = $1; engine = $9 }
	/ murmur: typed / { print engine, int((ready - $1) / 1000 + $6 + 0.5), int(($1 - ready) / 1000 + 0.5), int($6 + 0.5) }
' "$dir/log" > "$dir/runs"
printf '%-12s %6s %8s %8s\n' ms median fastest slowest
column=0
for stage in engine "text ready" typing total; do
	column=$((column + 1))
	mapfile -t sorted < <(cut -d' ' -f$column "$dir/runs" | sort -n)
	printf '%-12s %6d %8d %8d\n' "$stage" "${sorted[$((${#sorted[@]} / 2))]}" "${sorted[0]}" "${sorted[-1]}"
done
echo "typed text, $runs times:"
sed 's/\([.!?]\) /\1\n/g' "$dir/typed" | sort | uniq -c
