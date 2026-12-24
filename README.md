# Murmur

Murmur is background dictation for Linux Wayland desktops, written in [Blood](https://github.com/anomalyco/blood). Hold a key, speak, and release. The text appears at your cursor.

![Murmur on Hyprland with Dictionary, History, and Settings side by side and the active recorder below](docs/overview.png)

While you speak, the [recorder](docs/recorder.png) floats at the bottom of the screen. Click the red drop in the tray to open your [dictation history](docs/window.png), dictionary, and settings.

Speech recognition runs on your computer. Audio is never written to disk, and neither audio nor text leaves the machine. Murmur uses the network only to download a speech model.

## Requirements

- Linux with Wayland and PipeWire 1.2 or later (native global shortcuts on Hyprland, or `org.freedesktop.portal.GlobalShortcuts` on KDE, GNOME, Sway, and Niri)
- An NVIDIA GPU driver (compute capability 7.5 or newer) for GPU acceleration, or CPU fallback. No CUDA toolkit is needed.
- [Blood](https://github.com/anomalyco/blood) 0.0.20 and Clang 19 or newer, to build from source

Install the build toolchain on Arch Linux.

	sudo pacman -S clang pipewire

## Install

Download the Linux build from the [latest release](https://github.com/mattmartinez/Murmur/releases/latest). It links only `libc.so.6` and needs no extra libraries or helper tools.

	tar -xzf murmur-v0.2.0-linux-x86_64.tar.gz
	./murmur-v0.2.0-linux-x86_64/murmur

## Build

	export PATH="$HOME/.blood/bin:$PATH"
	blood pkg fetch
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

The text stays on your clipboard while Murmur is running, so you can paste it again if the wrong window had focus.

Murmur pastes with Shift+Insert. Omarchy sets up Ghostty, foot, and Alacritty for that. Elsewhere, set your terminal to paste the clipboard with Shift+Insert, or it may paste your last mouse selection instead. If copying fails, Murmur types the text key by key.

A press shorter than 0.3 seconds does nothing, so a quick Right Ctrl shortcut still works. Pick another key in Settings if you hold Right Ctrl for other things. On desktops that use the `org.freedesktop.portal.GlobalShortcuts` portal, clicking **Hold to speak** opens the desktop shortcut dialog when the portal supports it.

Choose your input device under **Microphone** in Settings. **Automatic** follows the default PipeWire microphone. Setting `MURMUR_SOURCE` in the environment overrides the saved choice.

Click the tray drop to open the window. In Dictionary, pair what Murmur hears with what you want it to write.

Turn off **Show recording bar** in Settings to hide the recorder when you use the shortcut or a command. Escape still cancels dictation. **Try dictation** always shows the bar so you can finish or cancel with a click.

| Dictionary | Settings |
|---|---|
| ![Dictionary with spoken phrases paired with their spellings](docs/dictionary.png) | ![Settings for the model, GPU, microphone, shortcut, cleanup, history, and recording bar](docs/settings.png) |

The same binary controls a running Murmur.

	murmur toggle
	murmur cancel
	murmur show
	murmur status
	murmur clear
	murmur quit

Run `murmur help` for the full list. On compositors without Hyprland or the `org.freedesktop.portal.GlobalShortcuts` portal, bind a key to `murmur toggle`.

## Models

| Model | Download | Notes |
|---|---|---|
| Whisper large-v3 | 1.08 GB | Default. The most accurate. |
| Parakeet | 669 MB | The fastest. Runs in pure Blood on CPU and NVIDIA GPUs. |
| Whisper small | 190 MB | For modest hardware. |

On an RTX 2080 Ti, a 6 second clip takes about 325 ms in Whisper large-v3, 70 ms in Whisper small, and 55 ms in Parakeet. The text lands about 0.4 seconds after you release the key. Murmur frees the model after 10 idle minutes.

Murmur downloads models with Blood's built-in HTTP and TLS 1.3 client. That client uses IPv4 only, ignores `HTTPS_PROXY`, and relies on early pre-alpha TLS. Every download is verified against its pinned SHA-256 hash before Murmur installs it.

### GPU selection

Choose a graphics card or the CPU under **GPU** in **Settings**. **Automatic** picks the card with the most free memory. If your chosen card is missing or lacks room for the model, Murmur uses the CPU.

Murmur remembers your choice and reloads the model without restarting. If you change devices during dictation, Murmur finishes that dictation first. Hover over the tray drop or run `murmur status` to check which device has the model loaded.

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
- The capsule and Hyprland shortcuts are tested on Hyprland 0.57. Desktop portal shortcuts are verified against `org.freedesktop.portal.GlobalShortcuts` protocol tests.

## How it is built

Murmur is pure Blood from top to bottom and links only `libc.so.6`. Blood handles state, drawing, layout, text cleanup, settings, HTTPS downloads, SHA-256 checks, the control socket, D-Bus tray and `org.freedesktop.portal.GlobalShortcuts`, Wayland surfaces and clipboard, virtual keyboard typing, XKB keymaps, WOFF2 and TrueType font rasterization, PipeWire audio capture and microphone discovery, Hyprland shortcuts, and Whisper plus Parakeet speech inference. On NVIDIA GPUs, Murmur emits PTX kernels directly from Blood and loads them at runtime through the regular NVIDIA driver (`libcuda.so.1`) with no CUDA toolkit or C libraries.

Render any view to a file to check a design change.

	./murmur render history history.png

## Contributing

Read [CONTRIBUTING.md](CONTRIBUTING.md) before you send a change.

## License

Murmur is under the [MIT license](LICENSE). The bundled fonts are under the SIL Open Font License.
