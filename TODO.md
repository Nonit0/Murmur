# Murmur TODO

Murmur currently contains 3,757 lines of Blood, 1,904 lines of handwritten C in `host/`, and 8,177 lines of generated Wayland C glue in `host/protocols/`. The long-term goal is to delete `host/`, drop all 12 linked C libraries in `package.blood`, and ship Murmur as a single pure Blood binary with zero external helper programs.

## Drop external helper programs

- [ ] Replace `sha256sum` in `engine.blood` with a pure Blood SHA-256 stream over `std.sys.Fs` so model checks run in process.
- [ ] Replace `curl` in `engine.blood` with Blood's `http` and `http.tls` packages once `tls` matures past pre-alpha, keeping resumable downloads and hash verification.
- [ ] Replace `wl-copy` and `wl-paste` in `desktop.blood` by speaking `zwlr_data_control_manager_v1` or `ext_data_control_manager_v1` over the Wayland socket.

## Rewrite the C host in Blood

Each task removes one C file in `host/` and its linked system libraries, ordered from smallest jump to hardest rewrite.

- [ ] Rewrite `host/events.c` (129 lines) in Blood using `std.sync.Channel` and `std.sys.Poll`. Delete the five-integer event ring buffer and send typed Blood enums straight to the main loop.
- [ ] Rewrite `host/type.c` (168 lines) in Blood and drop `xkbcommon`. Build XKB keymap strings with `std.bytes.Bytes`, replace keysym lookups with a static Unicode keysym table, and drive `zwp_virtual_keyboard_v1` directly from Blood.
- [ ] Rewrite `host/tray.c` (288 lines) in Blood and drop `libsystemd`. Implement the D-Bus binary wire protocol over `std.sys.Unix` to serve `org.kde.StatusNotifierItem`, `com.canonical.dbusmenu`, and `org.freedesktop.portal.Settings`.
- [ ] Rewrite `host/wayland.c` (607 lines), delete all 8,177 lines in `host/protocols/`, and drop `wayland-client`. Implement the Wayland binary wire protocol over a Unix domain socket with `SCM_RIGHTS` file descriptor passing, `memfd_create`, and `mmap`. Generate Blood protocol stubs directly from the Wayland XML files using Blood's `xml` package.
- [ ] Rewrite `host/text.c` (194 lines) in Blood and drop `freetype`, `harfbuzz`, and `fontconfig`. Decompress bundled WOFF2 fonts with Blood's `brotli` package, parse TrueType and OpenType font tables, rasterize glyph outlines onto `Canvas`, and scan system font directories directly for fallback faces.
- [ ] Replace the C `#embed` asset helpers in `host/text.c` once Blood supports compile-time binary embeds natively.
- [ ] Rewrite `host/audio.c` (116 lines) in Blood and drop `pipewire-0.3`. Speak the native PipeWire socket protocol and SPA POD framing over shared `memfd` audio rings, or capture straight from ALSA PCM devices through `ioctl`.

## Pure Blood speech inference

This is the final stage that removes `host/speech.c` (354 lines), `whisper`, `parakeet`, `ggml`, and `ggml-base`.

- [ ] Load Whisper and Parakeet weights in Blood with Blood's `gguf` package and implement `Q5_0`, `Q8_0`, and `F16` tensor dequantization.
- [ ] Build the 16 kilohertz log-mel spectrogram front end in Blood with a Fast Fourier Transform and Hann window.
- [ ] Implement the Whisper encoder, cross-attention decoder, and token search loop in Blood using Blood's `blas` package on the CPU as a verified reference path.
- [ ] Build a GPU compute backend in Blood using Blood's `gpu` and `shader` packages, Vulkan compute shaders, or direct PTX execution through `libcuda.so` so transcription matches `whisper.cpp` speed on NVIDIA and AMD cards.
- [ ] Port Parakeet FastConformer inference and decoding to the same Blood tensor runtime.

## Product and desktop goals

- [ ] Add streaming dictation so words appear as you speak instead of waiting for key release.
- [ ] Add pure Blood voice activity detection for hands-free continuous dictation.
- [ ] Support `org.freedesktop.portal.GlobalShortcuts` so hold-to-speak works on Sway, Niri, KDE, and GNOME in addition to Hyprland.
- [ ] Add a microphone selector in Settings so users do not need `MURMUR_SOURCE`.
- [ ] Add language selection and per-app dictionary profiles in Settings.
- [ ] Support `zwp_text_input_v3` so text fields inside Murmur work with input methods such as `fcitx5`.
- [ ] Package Murmur for the Arch User Repository (`murmur-bin` and `murmur-git`) and include a systemd user unit for autostart.
