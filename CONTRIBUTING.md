# Contributing to Murmur

Murmur runs on Linux only. Pull requests for macOS, Windows, or phones will not be merged.

Follow these standards for code, docs, and commits in this repository.

## Code and comments

Keep code self-explanatory through names, types, and tests instead of prose.

- Delete narration comments, section banners, commented-out code, and workaround excuses.
- Keep comments only for license headers, public API contracts, or non-obvious behavior forced by a speech engine, a desktop protocol, Blood, or the operating system.
- When code in this repository feels surprising enough to need a comment, rename, extract, or type it instead.
- Do not add lint suppressions that hide correctness or safety checks.
- Write everything in Blood. Do not add C files or link external libraries beyond `libc.so.6`.

## Design and privacy

- Keep the look you see in `docs/`. Compare your change with `./murmur render`.
- Never write audio to disk, and never log what someone said.

## Agent instructions and rules

Encode every enforceable constraint in Blood types, capability layers, unit tests, or `.gitignore` before writing prose.

- Delete any doc or rule that restates source layout, flags, or `.gitignore` entries.
- Keep `AGENTS.md` limited to short guardrails that the compiler cannot enforce on its own.

## Documentation and commit messages

Write docs and commit messages so a tired engineer understands them on the first read.

- Use short, active sentences in present tense with one idea per sentence.
- Write sentence-case headings, straight quotes, serial commas, and tab-indented code snippets.
- Avoid em dashes, en dashes, slashes in prose, mid-sentence colons, vague hedging, and filler vocabulary.
- Spell out abbreviations and arrows in prose, and write real symbol, file, and command names.
- Verify every number, benchmark claim, and command at the commit that lands it.

## Pre-push check

Turn on the pre-push hook once per clone.

	git config core.hooksPath .githooks

The hook runs `tools/check.sh`, and CI runs the same script on every pull request. It needs `jq` and `curl`. [Bandage](https://github.com/anveld-dev/bandage) finds dead code, repeated code, and overly complex functions, and fails only on problems your change adds. The first run downloads it.

Bandage also fails when your change gives Murmur or a dependency a new capability or C access in `package.blood`. If the change needs it, give the reason on the line above.

	// bandage-ignore-next-line new-access -- reason

To see whether a change makes dictation faster, run `tools/bench.sh` with a speech recording before and after it. It needs `foot`, `jq`, PipeWire, Sway, and WirePlumber.

Before you push a feature or doc change, also run a fresh review against `git diff main` to remove unnecessary comments and prune duplicate prose.
