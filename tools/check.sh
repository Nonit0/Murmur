#!/bin/bash
# Runs every check a change must pass. The pre-push hook and CI both call it.
#
#	tools/check.sh
#
# Bandage compares with BANDAGE_BASE, or origin/main when that is unset, and fails only on new findings.
set -euo pipefail
cd "$(dirname "$0")/.."
# Git sets these for hooks, and they would mislead the Git commands that Blood and Bandage run.
unset $(git rev-parse --local-env-vars)
export PATH="$HOME/.blood/bin:$PATH"

bandage_version=0.2.0
bandage_sha256=43d508a6e057efebcef180f60c52d5eec6c434164974324547af03bab940138d
bandage=${XDG_CACHE_HOME:-$HOME/.cache}/murmur-tools/bandage-$bandage_version

if [ ! -x "$bandage" ]; then
	echo "==> download Bandage $bandage_version"
	tmp=$(mktemp -d)
	trap 'rm -rf -- "$tmp"' EXIT
	curl --fail --silent --show-error --location --retry 3 -o "$tmp/bandage.tar.gz" \
		"https://github.com/anveld-dev/bandage/releases/download/v$bandage_version/bandage-linux-x86_64.tar.gz"
	echo "$bandage_sha256  $tmp/bandage.tar.gz" | sha256sum --check --quiet
	tar -xzf "$tmp/bandage.tar.gz" -C "$tmp" bandage
	install -D "$tmp/bandage" "$bandage"
fi

echo "==> blood pkg fetch"
blood pkg fetch
echo "==> blood check"
blood check --all-errors
echo "==> blood test"
blood test
echo "==> Omarchy adapters"
tools/test-omarchy.sh
echo "==> blood lint"
lint_failed=
findings=$(blood --json lint | jq -r '.findings[] | select(.def_name | startswith("murmur.")) | "\(.def_name): \(.rule): \(.message)"') || lint_failed=1
if [ -n "$findings$lint_failed" ]; then
	echo "${findings:-blood lint failed. Run it to see why.}"
	exit 1
fi
echo "ok: lint"
echo "==> bandage audit"
"$bandage" audit --base "${BANDAGE_BASE:-origin/main}" --fail-on warn ${GITHUB_ACTIONS:+--format github} \
	--config <(printf 'rules.%s = "warn"\n' new-access missing-suppression-reason)
