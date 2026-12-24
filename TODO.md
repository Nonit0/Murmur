# Murmur TODO

Murmur now contains 23,416 lines of Blood, zero C files, zero external helper programs, and links only `libc.so.6`. Every item in the zero-C roadmap is complete, leaving only product and desktop features below.

## Drop external helper programs

- [x] Replace `sha256sum` in `engine.blood` with a pure Blood SHA-256 stream over `std.sys.Fs` so model checks run in process.
- [x] Replace `curl` in `engine.blood` with Blood's `http` package (using `tls` 1.3), keeping resumable downloads and hash verification.
- [x] Replace `wl-copy` and `wl-paste` in `desktop.blood` by speaking `zwlr_data_control_manager_v1` or `ext_data_control_manager_v1` over the Wayland socket.

## Rewrite the C host in Blood

Each task removes one C file in `host/` and its linked system libraries, ordered from smallest jump to hardest rewrite.

- [x] Rewrite `host/events.c` (129 lines) in Blood using `std.sync.Channel` and `std.sys.Poll`. Delete the five-integer event ring buffer and send typed Blood enums straight to the main loop.
- [x] Rewrite `host/type.c` (168 lines) in Blood and drop `xkbcommon`. Build XKB keymap strings with `std.bytes.Bytes`, replace keysym lookups with a static Unicode keysym table, and drive `zwp_virtual_keyboard_v1` directly from Blood.
- [x] Rewrite `host/tray.c` (288 lines) in Blood and drop `libsystemd`. Implement the D-Bus binary wire protocol over `std.sys.Unix` to serve `org.kde.StatusNotifierItem`, `com.canonical.dbusmenu`, and `org.freedesktop.portal.Settings`.
- [x] Rewrite `host/wayland.c` (607 lines), delete all 8,177 lines in `host/protocols/`, and drop `wayland-client`. Implement the Wayland binary wire protocol over a Unix domain socket with `SCM_RIGHTS` file descriptor passing, `memfd_create`, and `mmap`. Generate Blood protocol stubs directly from the Wayland XML files using Blood's `xml` package.
- [x] Rewrite `host/text.c` (194 lines) in Blood and drop `freetype`, `harfbuzz`, and `fontconfig`. Decompress bundled WOFF2 fonts with Blood's `brotli` package, parse TrueType and OpenType font tables, rasterize glyph outlines onto `Canvas`, and scan system font directories directly for fallback faces.
- [x] Replace the C `#embed` asset helpers in `host/text.c` once Blood supports compile-time binary embeds natively.
- [x] Rewrite `host/audio.c` (116 lines) in Blood and drop `pipewire-0.3`. Speak the native PipeWire socket protocol and SPA POD framing over shared `memfd` audio rings, or capture straight from ALSA PCM devices through `ioctl`.

## Pure Blood speech inference

This is the final stage that removes `host/speech.c` (354 lines), `whisper`, `parakeet`, `ggml`, and `ggml-base`.

- [x] Load Whisper weights in Blood from GGML files and implement `Q5_0`, `Q5_1`, `Q8_0`, and `F16` tensor dequantization.
- [x] Build the 16 kilohertz log-mel spectrogram front end in Blood with a Fast Fourier Transform and Hann window.
- [x] Implement the Whisper encoder, cross-attention decoder, and token search loop in Blood on the CPU as a verified reference path.
- [x] Build a GPU compute backend in Blood using direct PTX execution through `libcuda.so.1` so transcription matches `whisper.cpp` speed on NVIDIA cards.
- [x] Port Parakeet FastConformer inference and decoding to Blood on CPU and CUDA PTX.

## Product and desktop goals

- [ ] Add streaming dictation so words appear as you speak instead of waiting for key release.
- [ ] Add pure Blood voice activity detection for hands-free continuous dictation.
- [ ] Support `org.freedesktop.portal.GlobalShortcuts` so hold-to-speak works on Sway, Niri, KDE, and GNOME in addition to Hyprland.
- [ ] Add a microphone selector in Settings so users do not need `MURMUR_SOURCE`.
- [ ] Add language selection and per-app dictionary profiles in Settings.
- [ ] Support `zwp_text_input_v3` so text fields inside Murmur work with input methods such as `fcitx5`.
- [ ] Package Murmur for the Arch User Repository (`murmur-bin` and `murmur-git`) and include a systemd user unit for autostart.
