<div align="center">
  <img src="assets/app.svg" width="128" height="128" alt="Boring Audio Player icon" />
  <h1>Boring Audio Player</h1>
  <p>A clean, translucent popup audio player for Windows 11. No library, no playlists, no install — just open a track and it closes when playback ends.</p>
  <p>
    <a href="https://github.com/ajay230ps/Boring-Audio-Player-Windows/releases/latest"><img src="https://img.shields.io/github/v/release/ajay230ps/Boring-Audio-Player-Windows?style=flat-square&label=release" alt="Release" /></a>
    <img src="https://img.shields.io/badge/platform-Windows%2011%20x64-0078D4?style=flat-square" alt="Platform" />
    <a href="LICENSE"><img src="https://img.shields.io/github/license/ajay230ps/Boring-Audio-Player-Windows?style=flat-square" alt="License" /></a>
  </p>
</div>

<p align="center">
  The desktop counterpart to <a href="https://github.com/ajay230ps/Boring-Popup-Player"><strong>Boring Popup Player</strong></a> for Android.
</p>

## Features

- **No bloat, no install:** Opens instantly as a portable Windows 11 popup window — no library scanning, playlists, or background services.
- **Plays almost anything:** Powered by `libmpv` (FFmpeg + WASAPI) in isolated audio-only mode (`FLAC`, `ALAC`, `Opus`, `MP3`, `AAC`, `OGG`, `WAV`, `MKA`, `AC3/EAC3`, `DTS`, `APE`, `WavPack`, and more) without touching your global `mpv.conf`.
- **Native Windows 11 Acrylic UI:** Compact `384 × 200` translucent card using Windows 11's native Acrylic backdrop (`DWMSBT_TRANSIENTWINDOW`), rounded corners, Per-Monitor V2 DPI scaling, automatic Light/Dark mode (plus right-click toggle), and Pixel Blue accents.
- **Crisp Typography:** Uses Windows 11's built-in **Segoe UI Variable** (`Display` for titles, `Text` for artist/album metadata and the quality badge) paired with **IBM Plex Sans Condensed** (falling back to **Consolas**) for technical details, timestamps, speed, and `±10s`.
- **Technical Details + Centered Quality Badge:** Shows technical audio specs (`FLAC · 16-bit · 44.1 kHz · 960 kbps`) directly under the artist/album line, and an Apple Music-style quality badge with custom vector icons (flowing wave for Lossless/Hi-Res, double-D for Dolby/Atmos, 5.1 ring for DTS, beamed note for High Quality, single note for Standard) (`Hi-Res Lossless`, `Lossless`, `Dolby Atmos`, `Dolby`, `DTS`, `High Quality`, `Standard`) center-aligned between the seekbar and Play/Pause button.
- **Unconstrained floating sliders:** Click **Speed** (`0.25×`–`2.0×`) or **Volume** to reveal floating horizontal sliders that extend freely outside the card edges without stealing focus.
- **Clean lifecycle:** Auto-closes when the track finishes, supports single-instance handoff (opening another file replaces the current track), and accepts drag-and-drop.
- **Windows media integration:** Displays cover art, metadata, and playback timeline in Windows 11 Quick Settings and works with hardware media keys (SMTC).

## Usage

1. Download **`BoringAudioPlayer-win64-portable.zip`** from the [Releases](https://github.com/ajay230ps/Boring-Audio-Player-Windows/releases/latest) page and extract it to a permanent folder.
2. Double-click **`Register_OpenWith.bat`** to add Boring Audio Player to Windows 11's **Open with** menu (no admin rights required).
3. Right-click any audio file in File Explorer → **Open with** → **Boring Audio Player**.

To cleanly remove it from **Open with** and the Start Menu, run **`Unregister_OpenWith.bat`**.

## Keyboard & Mouse Controls

| Control | Action |
| :--- | :--- |
| `Space` | Play / Pause |
| `Left` / `Right` | Seek `-10s` / `+10s` |
| `Up` / `Down` or Mouse Wheel | Volume `+5%` / `-5%` |
| `[` / `]` | Playback Speed `-0.25×` / `+0.25×` (`0.25×`–`2.0×`) |
| `Backspace` (or Right-Click Speed) | Reset Playback Speed to `1.0×` |
| `M` (or Right-Click Volume) | Mute / Unmute |
| `Ctrl+O` | Open another audio file |
| Right-Click Card | Switch System / Dark / Light theme |
| `Esc` / `Alt+F4` | Close popover / Close player immediately |
| Drag & Drop | Drop any audio file onto the card to play it |

## Bundled Fonts (Optional)

The player automatically loads any `.ttf` or `.otf` font placed in `assets/fonts/` (copied to `fonts/` next to `BoringAudioPlayer.exe` during build) using `FR_PRIVATE` — no system install required. Drop **IBM Plex Sans Condensed** (`IBMPlexSansCondensed-Regular.ttf`, `IBMPlexSansCondensed-Medium.ttf`, `IBMPlexSansCondensed-SemiBold.ttf`) into `assets/fonts/` before building to bundle it portably; otherwise it falls back to `IBM Plex Mono` → `Consolas`.

## Credits

- **Inspiration:** [Boring Popup Player](https://github.com/ajay230ps/Boring-Popup-Player) (Android) and the visual style of Windows Media Player & Auxio (by [OxygenCobalt](https://github.com/OxygenCobalt/Auxio)).
- **[libmpv / mpv](https://github.com/mpv-player/mpv) & [FFmpeg](https://ffmpeg.org/):** Audio playback engine and universal codec decoding (prebuilt Windows x86_64 binaries via [shinchiro/mpv-winbuild-cmake](https://github.com/shinchiro/mpv-winbuild-cmake), GPL-3.0).
- **[TagLib](https://github.com/taglib/taglib):** Audio metadata and embedded cover art extraction (v2.3.2, LGPL-2.1-only OR MPL-1.1).
- See [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt) for full component license notices.

## License

This project's source code is licensed under the [MIT License](LICENSE). Bundled third-party components (`libmpv-2.dll` and `TagLib`) remain under their respective licenses.

---

> **Disclaimer:** This project was vibe-coded with AI assistance. It works well for my personal use, but expect occasional quirks and feel free to fork or report issues.
