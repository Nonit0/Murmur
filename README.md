# Murmur

[![CI](https://github.com/mattmartinez/Murmur/actions/workflows/ci.yml/badge.svg)](https://github.com/mattmartinez/Murmur/actions/workflows/ci.yml)
[![Blood Security](https://github.com/mattmartinez/Murmur/actions/workflows/blood-security.yml/badge.svg)](https://github.com/mattmartinez/Murmur/actions/workflows/blood-security.yml)
[![Latest release](https://img.shields.io/github/v/release/mattmartinez/Murmur?style=flat-square&label=release&color=2da44e)](https://github.com/mattmartinez/Murmur/releases/latest)
[![Blood 0.0.20](https://img.shields.io/badge/Blood-0.0.20-fa2341?style=flat-square)](https://github.com/anomalyco/blood/releases/tag/v0.0.20)
[![MIT license](https://img.shields.io/badge/license-MIT-007ec6?style=flat-square)](LICENSE)

Murmur is background dictation for Linux desktops on Wayland or X11, written in [Blood](https://github.com/anomalyco/blood). Hold a key, speak, and release. The text appears at your cursor.

https://github.com/user-attachments/assets/67ac46af-6a3c-4098-8208-2efe9f5362f8

![Murmur on Hyprland with Dictionary, History, and Settings side by side and the active recorder below](docs/overview.png)

While you speak, the [recorder](docs/recorder.png) floats at the bottom of the screen. Click the red drop in the tray to open your [dictation history](docs/window.png), dictionary, and settings.

Speech recognition runs on your computer. Audio is never written to disk, and neither audio nor text leaves the machine. Murmur uses the network only to download a speech model.

## Requirements

- Linux with PipeWire 1.0 or later
- For the hold key, one of these:
  - Hyprland
  - A Wayland desktop with a portal that supports `org.freedesktop.portal.GlobalShortcuts`, as on KDE, GNOME, and Niri
  - An X11 desktop, such as Cinnamon
- An NVIDIA driver and a GPU with compute capability 7.5 or newer for the fastest results. Murmur runs on the CPU without them.

## Install on Omarchy or Arch Linux

	sudo pacman -S --needed base-devel
	mkdir murmur-pkg && cd murmur-pkg
	curl -LO https://github.com/mattmartinez/Murmur/releases/latest/download/PKGBUILD
	makepkg -si

`makepkg` checks the release archive against its hash before it installs anything. If you already run Murmur another way, quit it and remove its autostart entry first.

On Omarchy, select Murmur.

	omarchy default dictation murmur

On other Arch desktops, start the service.

	systemctl --user enable --now murmur.service

Both start Murmur now and at every login. On Omarchy, **Right Alt** also works as a hold key and **Alt+Space** toggles dictation.

To remove Murmur from Omarchy and keep your models, settings, and history, run `omarchy-remove-dictation-murmur`.

## Install on other distributions

Download the archive from the [latest release](https://github.com/mattmartinez/Murmur/releases/latest), extract it, and run `murmur`. It links only `libc.so.6`.

To start it with Hyprland, add this line to `~/.config/hypr/hyprland.lua` with the full path to your copy.

	hl.on("hyprland.start", function() hl.exec_cmd("/path/to/murmur") end)

On Cinnamon and other X11 desktops, add the full path to your copy under **Startup Applications**. Murmur uses X11 when `DISPLAY` is set and the session is not a Wayland one.

## Use

1. Hold Right Ctrl and speak.
2. Release the key. Murmur types the text into the focused app.
   To talk without holding the key, tap it twice quickly, speak, and press it once to finish.
3. Press Escape to cancel.
4. Press Super+Alt+V to type your last dictation again.

The first run downloads a speech model. The first load on a new GPU can take a minute while the driver compiles its code. Later loads take about a second.

A press shorter than 0.3 seconds does nothing, so a quick Right Ctrl shortcut still works. Two of them in a row count as a double tap, and Escape cancels the recording. You can pick other keys under **Hold to speak** and **Paste last** in Settings.

Click the tray drop to open the window. Rest the pointer on a setting to see what it does. In Dictionary, pair what Murmur hears with what you want it to write.

To fix a dictation, click its text in History, edit it, and press Enter. Escape keeps the old text. Murmur then lists the phrases you changed, and **Add to dictionary** makes it write them your way from then on. The text you already typed into another app does not change.

| Dictionary | Settings |
|---|---|
| ![Dictionary with spoken phrases paired with their spellings](docs/dictionary.png) | ![Settings for the model, GPU, microphone, language, shortcuts, cleanup, history, clipboard, and recording bar](docs/settings.png) |

- **Preserve clipboard** types the text and leaves your clipboard alone. Turn it off to paste with Shift+Insert and keep the text on your clipboard.
- **Microphone** follows the default PipeWire source on **Automatic**. `MURMUR_SOURCE` overrides it.
- **Language** is the language you speak. **Automatic** detects it from the start of each dictation, which can go wrong on short ones. Parakeet always detects it, knows only 25 European languages, and can slip into English on short clips. Use Whisper for other languages. **Clean up speech** removes "um" only when Language is English, because it is a word in German and Portuguese.
- **GPU** picks the card with the most free memory on **Automatic**. Murmur uses the CPU when the card is missing or too full.
- **Show recording bar** hides the recorder when it is off. Escape still cancels.

If you switch windows on Hyprland or X11 after you release the key, Murmur stops typing. Run `murmur copy-last` to copy the whole dictation.

If the model or the microphone fails, Murmur keeps the audio in memory. Click the message, or run `murmur retry`, to transcribe it again. Murmur drops the audio when a dictation succeeds, when you run `murmur clear`, or when it quits.

Run `murmur status` to see the loaded model and device, and `murmur help` for every command. If your desktop has no global shortcuts, bind keys to `murmur toggle` and `murmur paste-last`.

## Models

A new setup downloads Whisper large-v3 when an NVIDIA card has enough free memory, and Parakeet otherwise. Change it under **Model** in Settings.

| Model | Download | 6 second clip on an RTX 2080 Ti |
|---|---|---|
| Whisper large-v3 | 1.08 GB | 325 ms |
| Parakeet | 669 MB | 55 ms |
| Whisper small | 190 MB | 70 ms |

Murmur checks every download against a pinned SHA-256 hash. It frees the model after 10 idle minutes.

## Files

| Path | Contents |
|---|---|
| `~/.config/murmur/settings.json` | Settings and dictionary |
| `~/.local/share/murmur/history.jsonl` | Recent dictations, readable only by you |
| `~/.local/share/murmur/models/` | Speech models |
| `~/.cache/murmur/cuda/` | Compiled GPU code |

Whisper knows more languages than Settings lists. To use one, set `"language"` in the settings file to its code, such as `"th"`, and restart Murmur.

Set `MURMUR_DEBUG=1` to log each step. Logs never contain what you said.

## Limits

- The recorder stays at the bottom of the screen, because Wayland does not say where the text cursor is.
- On X11, Murmur lends unused keys to characters your layout has no key for, such as "á" or "€", and clears them five seconds later. An app that reads the keyboard layout only at startup can miss those characters. Turn off **Preserve clipboard** to paste there instead.
- On X11, text on the clipboard goes away when Murmur quits, and the scale follows `Xft.dpi` when Murmur starts.
- The text fields in the Murmur window do not support input methods.
- Model downloads use IPv4 only and ignore `HTTPS_PROXY`.
- Murmur is tested on Hyprland 0.57. Protocol tests cover the desktop portal, but nobody has confirmed it on a real desktop.
- X11 is tested on private servers with Metacity and Muffin, and with PipeWire 1.0.5. On a real Cinnamon desktop, only the start, the tray, and the recorder have been checked.

## Build from source

Murmur is pure Blood, from the PipeWire, Wayland, and X11 clients to speech recognition. On NVIDIA GPUs it generates its own kernels and loads them through the driver, so you do not need the CUDA toolkit.

Install [Blood](https://github.com/anomalyco/blood) 0.0.20 and Clang 19 or newer.

	export PATH="$HOME/.blood/bin:$PATH"
	blood pkg fetch
	blood test
	blood build --release -o ./murmur

Run `tools/package-arch.sh` to build the release archive and the Arch package.

## Contributing

Read [CONTRIBUTING.md](CONTRIBUTING.md) before you send a change.

## License

Murmur is under the [MIT license](LICENSE). The bundled fonts are under the SIL Open Font License.
