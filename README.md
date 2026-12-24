# Murmur

[![CI](https://github.com/mattmartinez/Murmur/actions/workflows/ci.yml/badge.svg)](https://github.com/mattmartinez/Murmur/actions/workflows/ci.yml)
[![Blood Security](https://github.com/mattmartinez/Murmur/actions/workflows/blood-security.yml/badge.svg)](https://github.com/mattmartinez/Murmur/actions/workflows/blood-security.yml)
[![Latest release](https://img.shields.io/github/v/release/mattmartinez/Murmur?style=flat-square&label=release&color=2da44e)](https://github.com/mattmartinez/Murmur/releases/latest)
[![Blood 0.0.20](https://img.shields.io/badge/Blood-0.0.20-fa2341?style=flat-square)](https://github.com/anomalyco/blood/releases/tag/v0.0.20)
[![MIT license](https://img.shields.io/badge/license-MIT-007ec6?style=flat-square)](LICENSE)

Murmur is background dictation for Linux Wayland desktops, written in [Blood](https://github.com/anomalyco/blood). Hold a key, speak, and release. The text appears at your cursor.

![Murmur on Hyprland with Dictionary, History, and Settings side by side and the active recorder below](docs/overview.png)

While you speak, the [recorder](docs/recorder.png) floats at the bottom of the screen. Click the red drop in the tray to open your [dictation history](docs/window.png), dictionary, and settings.

Speech recognition runs on your computer. Audio is never written to disk, and neither audio nor text leaves the machine. Murmur uses the network only to download a speech model.

## Requirements

- Linux with Wayland and PipeWire 1.2 or later (native global shortcuts on Hyprland, or `org.freedesktop.portal.GlobalShortcuts` on KDE, GNOME, Sway, and Niri)
- An NVIDIA GPU driver (compute capability 7.5 or newer) for GPU acceleration, or CPU fallback. No CUDA toolkit is needed.
- [Blood](https://github.com/anomalyco/blood) 0.0.20 and Clang 19 or newer, to build from source

## Install

Download the Linux archive from the [latest release](https://github.com/mattmartinez/Murmur/releases/latest). Extract it and run the enclosed `murmur` binary. It links only `libc.so.6`.

### Omarchy and Arch Linux

The following steps use the 0.3 source tree. Install the build tools and Blood first.

	sudo pacman -S --needed base-devel clang pipewire
	export PATH="$HOME/.blood/bin:$PATH"
	blood pkg fetch
	tools/package-arch.sh
	sudo pacman -U dist/arch/murmur-dictation-bin-0.3.0-1-x86_64.pkg.tar.zst

The package installs Murmur, an application launcher, a systemd user service, and three Omarchy commands. Quit any manually started copy and remove its old autostart entry before switching.

On Omarchy, select Murmur from the terminal.

	omarchy default dictation murmur

This enables the user service for future logins. Hold **Right Alt** to speak or press **Alt+Space** to toggle. Omarchy owns the shortcuts. Murmur leaves your standalone shortcut setting alone. Use `murmur status` to check the first download.

To switch back, select your previous backend with `omarchy default dictation` followed by its name. To remove the package and keep your models, settings, and history, run `omarchy-remove-dictation-murmur`.

On other Arch desktops, start the packaged service with `systemctl --user enable --now murmur.service` in a Wayland session.

## Build a standalone binary

	export PATH="$HOME/.blood/bin:$PATH"
	blood pkg fetch
	blood test
	blood build --release -o ./murmur

## Run

	./murmur

On a new setup Murmur reuses an installed model when possible. For a fresh download it chooses Whisper large-v3 when a supported NVIDIA card has enough free memory, or Parakeet otherwise. Murmur verifies the download and remembers the choice. The first load on a new GPU can take a minute while the driver compiles its code. Later loads take about a second.

For a standalone Hyprland build, start Murmur with your session by adding this line to `~/.config/hypr/hyprland.lua`. Use the full path to your build.

	hl.on("hyprland.start", function() hl.exec_cmd("/path/to/murmur") end)

## Use

1. Hold Right Ctrl in standalone mode or Right Alt with the Omarchy integration. Speak.
2. Release the key. Murmur inserts the text into the focused app.
3. Press Escape or the capsule's close button to cancel.

**Preserve clipboard** is on by default. Murmur types through the Wayland virtual keyboard and leaves copied text, images, and files alone. Turn it off for the old Shift+Insert paste behavior. Some terminals bind Shift+Insert to the last mouse selection.

If Hyprland reports a focus change after release, Murmur stops insertion. Text already typed stays in place. Use `murmur copy-last` to copy the full result before you start another recording, clear history, or quit. This also works when the desktop lacks a virtual keyboard.

A press shorter than 0.3 seconds does nothing, so a quick Right Ctrl shortcut still works. Pick another key in Settings if you hold Right Ctrl for other things. On desktops that use the `org.freedesktop.portal.GlobalShortcuts` portal, clicking **Hold to speak** opens the desktop shortcut dialog when the portal supports it.

Choose your input device under **Microphone** in Settings. **Automatic** follows the default PipeWire microphone. Setting `MURMUR_SOURCE` in the environment overrides the saved choice.

Click the tray drop to open the window. In Dictionary, pair what Murmur hears with what you want it to write.

Turn off **Show recording bar** in Settings to hide the recorder when you use the shortcut or a command. Escape still cancels dictation. **Try dictation** always shows the bar so you can finish or cancel with a click.

| Dictionary | Settings |
|---|---|
| ![Dictionary with spoken phrases paired with their spellings](docs/dictionary.png) | ![Settings for the model, GPU, microphone, shortcut, cleanup, history, clipboard, and recording bar](docs/settings.png) |

The same binary controls a running Murmur.

	murmur open
	murmur toggle
	murmur copy-last
	murmur cancel
	murmur show
	murmur status
	murmur clear
	murmur quit

Run `murmur help` for the full list. On compositors without Hyprland or the `org.freedesktop.portal.GlobalShortcuts` portal, bind a key to `murmur toggle`.

## Models

| Model | Download | Notes |
|---|---|---|
| Whisper large-v3 | 1.08 GB | Default download on supported GPUs with enough free memory. |
| Parakeet | 669 MB | Default download on CPU. Also runs on NVIDIA GPUs. |
| Whisper small | 190 MB | For modest hardware. |

On an RTX 2080 Ti, a 6 second clip takes about 325 ms in Whisper large-v3, 70 ms in Whisper small, and 55 ms in Parakeet. Insertion time depends on the length of the transcript. Murmur frees the model after 10 idle minutes.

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
