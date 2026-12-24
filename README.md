# Murmur

Murmur is background dictation for Hyprland, written in [Blood](https://github.com/anomalyco/blood). Hold a key, speak, and release. The text appears at your cursor.

![Murmur window with a crimson audio splatter and recent dictations](docs/window.png)

A small drop sits in the tray. While you speak, a recorder capsule floats at the bottom of the screen.

<img src="docs/recorder.png" alt="Recorder capsule with a cancel button, red sound bars, a timer, and a confirm button" width="541">

The window holds your history, dictionary, and settings, and you rarely need to open it.

Speech recognition runs on your computer. Audio is never written to disk, and neither audio nor text leaves the machine. Murmur uses the network only to download a speech model.

## Requirements

- Linux with Hyprland and PipeWire
- [Blood](https://github.com/anomalyco/blood) 0.0.20 and Clang 19 or newer, to build from source
- whisper.cpp and ggml, plus the ggml CUDA backend to use an NVIDIA GPU
- FreeType, HarfBuzz, Fontconfig, xkbcommon, and the Wayland client library
- `wl-clipboard` and `curl`

Install the packages on Arch Linux.

	sudo pacman -S clang whisper-cpp ggml-cuda freetype2 harfbuzz fontconfig libxkbcommon wayland pipewire wl-clipboard curl

## Install

Download the Linux build from the [latest release](https://github.com/mattmartinez/Murmur/releases/latest). It is built on Arch Linux and needs the packages above, but not Blood or Clang.

	tar -xzf murmur-v0.1.1-linux-x86_64.tar.gz
	./murmur-v0.1.1-linux-x86_64/murmur

## Build

	export PATH="$HOME/.blood/bin:$PATH"
	blood test
	blood build --release -o ./murmur

## Run

	./murmur

The first run downloads the default speech model and checks its hash. The first load on a new GPU can take a minute while the driver compiles its code. Later loads take about a second.

Start Murmur with your session by adding this line to `~/.config/hypr/hyprland.lua`. Use the full path to your build.

	hl.on("hyprland.start", function() hl.exec_cmd("/path/to/murmur") end)

## Use

1. Hold Right Ctrl and speak.
2. Release the key. Murmur pastes the text into the focused app.
3. Press Escape or the capsule's close button to cancel.

The text stays on your clipboard, so you can paste it again if the wrong window had focus.

Murmur pastes with Shift+Insert. Omarchy sets up Ghostty, foot, and Alacritty for that. Elsewhere, set your terminal to paste the clipboard with Shift+Insert, or it may paste your last mouse selection instead. If copying fails, Murmur types the text key by key.

A press shorter than 0.3 seconds does nothing, so a quick Right Ctrl shortcut still works. Pick another key in Settings if you hold Right Ctrl for other things.

Click the tray drop to open the window. In Dictionary, pair what Murmur hears with what you want it to write.

| Dictionary | Settings |
|---|---|
| ![Dictionary with spoken phrases paired with their spellings](docs/dictionary.png) | ![Settings for the model, shortcut, cleanup, and history](docs/settings.png) |

The same binary controls a running Murmur.

	murmur toggle
	murmur cancel
	murmur show
	murmur status
	murmur clear
	murmur quit

Run `murmur help` for the full list. Other compositors have no hold shortcut, so bind a key to `murmur toggle` there.

## Models

| Model | Download | Notes |
|---|---|---|
| Whisper large-v3 | 1.08 GB | Default. The most accurate. |
| Parakeet | 669 MB | The fastest. Needs whisper.cpp 1.9.6 or newer, because 1.9.5 crashes while loading it. |
| Whisper small | 190 MB | For modest hardware. |

On an RTX 2080 Ti, a 6 second clip takes about 390 ms in Whisper large-v3 and about 35 ms in Parakeet. The text lands about 0.4 seconds after you release the key. Murmur picks the GPU with the most free memory and uses the CPU when none has room. It frees the model after 10 idle minutes.

## Files

| Path | Contents |
|---|---|
| `~/.config/murmur/settings.json` | Settings and dictionary |
| `~/.local/share/murmur/history.jsonl` | Recent dictations, readable only by you |
| `~/.local/share/murmur/models/` | Speech models |
| `~/.cache/murmur/cuda/` | Compiled GPU code |

Set `"language"` in the settings file to a code such as `"de"`, or to `""` to detect it. The default is `"en"`. Restart Murmur after you edit the file.

Set `MURMUR_DEBUG=1` to log each step. Logs never contain what you said.

## Limits

- Wayland does not tell Murmur where the text cursor is, so the capsule cannot move out of its way.
- The window's text fields do not support input methods.
- The capsule and the hold shortcut are tested on Hyprland 0.57 only.

## How it is built

Blood runs the app: state, drawing, layout, text cleanup, settings, downloads, the control socket, and Hyprland. A thin C layer in `host/` connects the libraries that only offer C interfaces: Wayland, PipeWire, whisper.cpp, FreeType, and D-Bus.

Render any view to a file to check a design change.

	./murmur render history history.png

## Contributing

Read [CONTRIBUTING.md](CONTRIBUTING.md) before you send a change.

## License

Murmur is under the [MIT license](LICENSE). The bundled fonts are under the SIL Open Font License.
