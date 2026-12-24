# Boring Audio Player

A lightweight, fast, native **Windows 11** translucent popup audio player built with **C++20, Win32, Direct2D/DirectComposition, `libmpv`, and `TagLib`**—the desktop counterpart to [Boring Popup Player](https://github.com/ajay230ps/Boring-Popup-Player).

Double-click any audio file, play it in a compact frosted Acrylic popup, and close it when you're done. No playlists, no library scanning, no bloat.

---

## Features

- **Compact Acrylic UI:** Fixed `384 × 200` borderless Windows 11 Acrylic popup (`DWMSBT_TRANSIENTWINDOW`) with rounded corners, native shadows, and automatic Light/Dark mode.
- **Unconstrained Floating Sliders:** Click the **Speed** pill (`0.25×`–`2.0×`, pitch-corrected) on the left or the **Volume** icon on the right to reveal floating horizontal sliders that extend freely outside the player window without stealing focus.
- **Live Audio Specs & Artwork:** Embedded cover art, centered **Title**, **Artist · Album**, and a live format pill (`FLAC · 24-bit · 48 kHz · 1411 kbps`, `MP3`, `OPUS`, `ALAC`, `WAV`, `AAC`, `AC3`, `EAC3`, `DTS`).
- **Smooth Controls:** Full-width seekbar with stacked timestamps, mirror-symmetric `-10s` / `+10s` buttons, mouse-wheel volume fine-tuning, and right-click context menu for theme switching.
- **Windows Integration:** Native **SMTC** (System Media Transport Controls) support and zero-admin **"Open with"** registration via `Register_OpenWith.bat`.
- **Truly Portable:** Single standalone executable with **Google Sans Flex** and **Roboto Mono** embedded directly inside the binary—no installation or system fonts required.

---

## Installation & Usage

1. Download **`BoringAudioPlayer-win64-portable.zip`** from the [Releases](https://github.com/ajay230ps/Boring-Audio-Player/releases) page.
2. Extract it anywhere on your PC and run **`BoringAudioPlayer.exe`** (or drag & drop an audio file onto it).
3. *(Optional)* Run **`scripts\Register_OpenWith.bat`** to add Boring Audio Player to Windows' **Open with** menu without admin rights.

### Keyboard & Mouse Shortcuts

| Input | Action |
| :--- | :--- |
| **Space** | Play / Pause |
| **Left / Right Arrow** | Seek `-10s` / `+10s` |
| **Up / Down Arrow** | Volume `+5%` / `-5%` |
| **Mouse Wheel** | Adjust Volume `±5%` (or Speed `±0.05×` over the Speed slider) |
| **Right-click Volume** | Mute / Unmute |
| **Right-click Speed** | Reset playback speed to `1.0×` |
| **Right-click Card** | Switch Theme (`Follow Windows` / `Dark` / `Light`), Reset Speed, Open File |
| **Esc** | Close active slider or exit player |

---

## Building

Push a version tag (`v*`) to trigger the automated Windows x64 build on **GitHub Actions**, or build locally with CMake 3.20+ and MSVC (C++20). Fonts are fetched automatically during the build and embedded as resources.

```bash
git tag v1.0.0
git push origin v1.0.0
```

---

## Credits & Acknowledgments

- **[libmpv](https://mpv.io/)** — High-precision audio decoding and pitch-corrected playback speed control.
- **[TagLib](https://taglib.org/)** (`2.3.2`) — Audio metadata, album art, and stream property extraction.
- **[Google Sans Flex](https://fonts.google.com/)** (`SIL OFL 1.1`) — Embedded proportional font for song title, artist, and album.
- **[Roboto Mono](https://fonts.google.com/specimen/Roboto+Mono)** (`SIL OFL 1.1`) — Embedded monospace font for timestamps, specs, and UI controls.
- **[Boring Popup Player](https://github.com/ajay230ps/Boring-Popup-Player)** — The Android counterpart that inspired this project.
- **UI & Icon Inspiration:** GNOME Decibels, Windows Media Player, and Auxio.

---

## License

This project is licensed under the **MIT License**. See [LICENSE](LICENSE) and [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt) for details.

---

## Disclaimer

> **Vibe-coded with AI:** This project was designed, iterated, and vibe-coded with the help of AI. While it has been tested and built for daily use, expect occasional quirks—issues, PRs, and feedback are always welcome.
