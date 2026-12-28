# Murmur TODO

## Any time

- [ ] Support `zwp_text_input_v3` so the text fields in the window work with input methods such as `fcitx5`.
- [ ] Add voice activity detection for hands-free dictation.
- [ ] Test login, reboot, and backend switching on a clean Omarchy installation.
- [ ] Submit `murmur-dictation-bin` to the Arch User Repository once more features are in.

## Someday

- [ ] Run on NVIDIA cards without the CUDA library. Murmur would have to talk to NVIDIA's kernel driver and compile its GPU code itself.
- [ ] Run without the system's libc. A possible replacement is [blibc](https://github.com/maria-rcks/blibc), which is written in Blood.
