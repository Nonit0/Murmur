# Murmur

[![CI](https://github.com/mattmartinez/Murmur/actions/workflows/ci.yml/badge.svg)](https://github.com/mattmartinez/Murmur/actions/workflows/ci.yml)
[![Blood Security](https://github.com/mattmartinez/Murmur/actions/workflows/blood-security.yml/badge.svg)](https://github.com/mattmartinez/Murmur/actions/workflows/blood-security.yml)
[![Latest release](https://img.shields.io/github/v/release/mattmartinez/Murmur?style=flat-square&label=release&color=2da44e)](https://github.com/mattmartinez/Murmur/releases/latest)
[![Blood 0.0.28](https://img.shields.io/badge/Blood-0.0.28-fa2341?style=flat-square)](https://github.com/anomalyco/blood/releases/tag/v0.0.28)
[![MIT license](https://img.shields.io/badge/license-MIT-007ec6?style=flat-square)](LICENSE)

Murmur is background dictation for Linux desktops on Wayland or X11, written in [Blood](https://github.com/anomalyco/blood). Hold a key, speak, and release. The text appears at your cursor.

https://github.com/user-attachments/assets/67ac46af-6a3c-4098-8208-2efe9f5362f8

![Murmur on Hyprland with Dictionary, History, and Settings side by side and the active recorder below](docs/overview.png)

While you speak, the [recorder](docs/recorder.png) floats at the bottom of the screen. You can [pick its color](#recorder-color) or match it to your desktop. Click the red drop in the tray to open your [dictation history](docs/window.png), dictionary, and settings.

Speech recognition runs on your computer. Audio is never written to disk, and neither audio nor text leaves the machine. Murmur uses the network only to download a speech model.

## Requirements

- Linux with PipeWire 1.0 or later
- A processor with AVX2. Most Intel and AMD processors have it since 2013 and 2015, but many Pentium, Celeron, and Atom ones do not.
- One of the desktops below, on Wayland or X11
- An NVIDIA driver and a GPU with compute capability 7.5 or newer for the fastest results. Murmur runs on the CPU without them.

| Desktop | Dictation key | How the text gets into the app |
|---|---|---|
| Hyprland 0.57 | Hold Right Ctrl | Typed |
| KDE Plasma 6.3 or newer | Hold F9 | Typed from Plasma 6.7 on, pasted before |
| GNOME 48 or newer | Hold F9 | Typed through IBus |
| Cinnamon, MATE, Xfce, LXQt, Unity, and other X11 desktops | Hold Right Ctrl | Typed, through IBus where it runs |
| Sway and Wayfire | Hold the key you bind | Typed |
| GNOME 46, Budgie 10.10, Niri, COSMIC, and labwc | Press the key you bind to start and again to finish | Typed |

KDE and GNOME ask you to allow the keys when Murmur starts for the first time. [Desktops](docs/desktops.md) shows how to bind the keys on the others, what is different on each desktop, and how to dictate on the [Ubuntu flavors](docs/desktops.md#ubuntu-flavors).

## Install on Omarchy or Arch Linux

	sudo pacman -S --needed base-devel
	mkdir murmur-pkg && cd murmur-pkg
	curl -LO https://github.com/mattmartinez/Murmur/releases/latest/download/PKGBUILD
	makepkg -si

`makepkg` checks the release archive against its hash before it installs anything. If you already run Murmur another way, quit it and remove its autostart entry first.

On Omarchy, select Murmur.

	omarchy default dictation murmur

On other Arch desktops, start the service. Sway, Wayfire, and labwc start Murmur from [their own config](docs/desktops.md) instead.

	systemctl --user enable --now murmur.service

Both start Murmur now and at every login. On Omarchy, **Right Alt** also works as a hold key and **Alt+Space** toggles dictation.

To remove Murmur from Omarchy and keep your models, settings, and history, run `omarchy-remove-dictation-murmur`.

## Install on Ubuntu or Debian

You need Ubuntu 24.04, Debian 13, or a newer version.

	wget -O murmur.deb https://github.com/mattmartinez/Murmur/releases/latest/download/murmur-dictation_amd64.deb
	sudo apt install ./murmur.deb

Open Murmur from your app list. From then on it starts at every login. The table of [Ubuntu flavors](docs/desktops.md#ubuntu-flavors) shows the dictation key on each of them.

To update, run the same two commands and log in again. If you installed Murmur from the archive before, remove that copy first.

	systemctl --user disable --now murmur.service
	rm ~/.local/bin/murmur ~/.local/share/systemd/user/murmur.service ~/.local/share/applications/io.github.mattmartinez.Murmur.desktop

## Install on other distributions

Download the archive from the [latest release](https://github.com/mattmartinez/Murmur/releases/latest) and install it for your user. It links only `libc.so.6` and needs glibc 2.36 or newer.

	tar -xzf murmur-v*-linux-x86_64.tar.gz
	cd murmur-v*-linux-x86_64
	sed -i "s|/usr/bin|$HOME/.local/bin|" murmur.service io.github.mattmartinez.Murmur.desktop
	install -Dm755 -t ~/.local/bin murmur
	install -Dm644 -t ~/.local/share/systemd/user murmur.service
	install -Dm644 -t ~/.local/share/applications io.github.mattmartinez.Murmur.desktop
	install -Dm644 -t ~/.local/share/icons/hicolor/scalable/apps murmur.svg
	systemctl --user enable --now murmur.service

KDE and GNOME give the keys only to an app with a desktop file, so do not skip it there. On Sway, Wayfire, and labwc, leave out the last command and start Murmur from [their own config](docs/desktops.md).

On Cinnamon and other X11 desktops, add the full path to your copy under **Startup Applications**. Murmur uses X11 when `DISPLAY` is set and the session is not a Wayland one.

## Use

1. Hold the dictation key and speak. It is Right Ctrl on Hyprland and X11, and F9 on KDE and GNOME.
2. Release the key. Murmur types the text into the focused app.
   To talk without holding the key, tap it twice quickly, speak, and press it once to finish.
3. To cancel, press Escape on Hyprland, X11, and GNOME. Elsewhere, click the X on the recorder.
4. Press Super+Alt+V to type your last dictation again.

The first run downloads a speech model. After that, loading it takes about a second.

A press shorter than 0.3 seconds does nothing, so a quick Right Ctrl shortcut still works. Two of them in a row count as a double tap. You can pick other keys under **Hold to speak** and **Paste last** in Settings.

If you speak two languages, give the second one [a key of its own](docs/desktops.md#a-key-for-a-second-language).

Click the tray drop to open the window. Rest the pointer on a setting to see what it does.

Murmur knows how to write more than 250 tools and apps that speech models get wrong, such as kubectl, Hyprland, and nginx. In Dictionary, add the names that it cannot know, such as your coworkers and your own projects. Murmur listens for them and spells them your way. If it still writes something else, pair what it hears with what you want it to write.

To fix a dictation, click its text in History, edit it, and press Enter. Escape keeps the old text. Murmur then lists the phrases you changed, and **Add to dictionary** makes it write them your way from then on. The text you already typed into another app does not change.

To delete a single dictation, rest the pointer on it and click the bin. `murmur clear` deletes them all.

| Dictionary | Settings |
|---|---|
| ![Dictionary with names, and with a spoken phrase paired with its spelling](docs/dictionary.png) | ![Settings for the model, GPU, microphone, language, shortcuts, cleanup, tech names, history, clipboard, recording bar, and recorder color](docs/settings.png) |

- **Preserve clipboard** types the text and leaves your clipboard alone. Turn it off to paste with Shift+Insert and keep the text on your clipboard.
- **Microphone** follows the default PipeWire source on **Automatic**. `MURMUR_SOURCE` overrides it. A Bluetooth headset needs a second or more to open its microphone, and the recorder says "wait" until it does. The next press within about 4 seconds starts at once. When the recorder says "muted?", the microphone sends only silence.
- **Language** is the language you speak. If you speak several, click the plus sign next to each in the list, and Murmur tells them apart by the start of each dictation. **Automatic** listens for every language, which goes wrong more often on short dictations. Parakeet always detects the language, knows only 25 European ones, and can slip into English on short clips. Use Whisper for other languages. **Clean up speech** removes "um" only when Language is English, because it is a word in German and Portuguese.
- **Spell tech names** covers the tools and apps that Murmur [already knows](src/app/tech_names.blood). Your dictionary comes first. If one of these names shows up where you did not say it, correct it in History and click **Add to dictionary**.
- **GPU** picks the card with the most free memory on **Automatic**. Murmur uses the CPU while the card is missing or too full.
- **Show recording bar** hides the recorder when it is off.

If you switch windows on Hyprland or X11 after you release the key, Murmur stops typing. Run `murmur copy-last` to copy the whole dictation. On GNOME, copy it from History.

If the model or the microphone fails, Murmur keeps the audio in memory. Click the message, or run `murmur retry`, to transcribe it again. Murmur drops the audio when a dictation succeeds, when you run `murmur clear`, or when it quits.

Run `murmur status` to see the loaded model and device, and `murmur help` for every command.

If something does not work, [open an issue](https://github.com/mattmartinez/Murmur/issues/new/choose) and paste what `murmur report` prints. It describes your computer and your settings. It contains nothing that you said and no word from your dictionary.

### Recorder color

The recorder is red at first. Pick another color under **Recorder color** in Settings, or let it match your desktop.

![The recorder in red, blue, green, purple, orange, and gray, and matched to Tokyo Night and Catppuccin Latte on Omarchy and to Breeze Dark on KDE Plasma](docs/recorder-colors.png)

**Match desktop** takes the colors of your Omarchy or KDE Plasma theme and follows every change, even while you speak. Other desktops share only dark or light mode, and some of them an accent color. The list leaves **Match desktop** out where the desktop shares nothing. GNOME on Wayland has no recorder, so the setting is not there.

## Models

A new setup downloads Whisper large-v3 when an NVIDIA card has enough free memory, and Parakeet otherwise. Change it under **Model** in Settings.

| Model | Download | 6 second clip on an RTX 2080 Ti |
|---|---|---|
| Whisper large-v3 | 1.08 GB | 130 ms |
| Parakeet | 669 MB | 31 ms |
| Whisper small | 190 MB | 37 ms |

Murmur checks every download against a pinned SHA-256 hash.

The model stays on the card between dictations, so the next one starts at once. When another program needs that memory, the driver moves the model out of the way. After 10 idle minutes, Murmur frees the model if less than a quarter of the card is free, if the card can power down, as in most laptops, or if the model runs on the CPU.

### Your own Whisper model

Some languages have a better Whisper model than large-v3. On 120 Swedish recordings, [KB-Whisper](https://huggingface.co/KBLab/kb-whisper-large) gets 5.1% of the words wrong and large-v3 gets 8.5%. On 110 Norwegian ones, [NB-Whisper](https://huggingface.co/NbAiLab/nb-whisper-large) gets 6.4% wrong and large-v3 gets 8.1%.

To use such a model, put its file into `~/.local/share/murmur/models/` and pick it under **Model**. Murmur reads multilingual models in the GGML format of whisper.cpp, with F16, Q5, or Q8 weights and a file name that ends in `.bin`. Both of these have a `ggml-model-q5_0.bin`, so rename it to something you recognize.

Murmur has no hash to check your own file against, so download it from a source you trust.

## Files

| Path | Contents |
|---|---|
| `~/.config/murmur/settings.json` | Settings and dictionary |
| `~/.local/share/murmur/history.jsonl` | Recent dictations, readable only by you |
| `~/.local/share/murmur/models/` | Speech models |
| `~/.cache/murmur/cuda/` | Compiled GPU code |

You can edit the settings file by hand or make it a link into your dotfiles. Murmur reads your changes at the next dictation. If the file has a mistake, Murmur says so, keeps the settings it had, and leaves a copy in `settings.json.bad`.

Whisper knows more languages than Settings lists. To use one, set `"language"` to its code, such as `"th"`, or to several, such as `"th en"`.

Set `MURMUR_DEBUG=1` to log each step. Logs never contain what you said.

## Limits

- The recorder stays at the bottom of the screen, because Wayland does not say where the text cursor is. GNOME allows no recorder, so Murmur writes a line at the text cursor there.
- In X11 apps that do not use IBus, Murmur lends unused keys to characters your layout has no key for, such as "á" or "€", and clears them five seconds later. An app that reads the keyboard layout only at startup can miss those characters. Turn off **Preserve clipboard** to paste there instead.
- On Cinnamon, Right Super also opens the menu, and the text lands in its search box. Choose another key under **Hold to speak**.
- On X11, text on the clipboard goes away when Murmur quits, and the scale follows `Xft.dpi` when Murmur starts.
- The text fields in the Murmur window do not support input methods.
- Model downloads use IPv4 only and ignore `HTTPS_PROXY`.
- I use Murmur on Hyprland 0.57. The other desktops are tested in virtual machines, with the versions listed in [Desktops](docs/desktops.md).

## Build from source

Murmur is pure Blood, from the PipeWire, Wayland, and X11 clients to speech recognition. On NVIDIA GPUs it generates its own kernels and loads them through the driver, so you do not need the CUDA toolkit.

Install [Blood](https://github.com/anomalyco/blood) 0.0.28 and Clang 19 or newer.

	export PATH="$HOME/.blood/bin:$PATH"
	blood pkg fetch
	blood test
	blood build --release -o ./murmur

Run `tools/package-arch.sh` to build the release archive and the Arch package, and then `tools/package-deb.sh` to build the Debian package.

## Contributing

Read [CONTRIBUTING.md](CONTRIBUTING.md) before you send a change.

## License

Murmur is under the [MIT license](LICENSE). The bundled fonts are under the SIL Open Font License.
