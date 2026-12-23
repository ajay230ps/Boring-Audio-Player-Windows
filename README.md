# Boring Audio Player

A tiny, fast, native **Windows 11** translucent popup audio player built with **C++20, Win32, Direct2D/DirectComposition, `libmpv`, `TagLib`, and embedded `JetBrains Mono`**—the desktop counterpart to [Auxio Popup Player](https://github.com/ajay230ps/Auxio-Popup-Player).

No library scanning. No playlists. No Electron or WebView2 bloat. Open an audio file from Windows File Explorer, listen, and it exits cleanly when the track finishes.

## Features
- **Universal Audio Codec Support:** Powered by bundled `libmpv` (FFmpeg + WASAPI) in isolated audio-only mode (`FLAC`, `ALAC`, `Opus`, `MP3`, `AAC`, `OGG`, `WAV`, `MKA`, `AC3/EAC3`, `DTS`, `APE`, `WavPack`, and more)—never touches your global `mpv.conf`.
- **Compact Native Windows 11 Acrylic Card (`384 × 200`):** True `DWMSBT_TRANSIENTWINDOW` frosted glass over DirectComposition, rounded corners, Per-Monitor V2 DPI scaling, automatic Windows Light/Dark mode (plus right-click toggle for System/Dark/Light), and Pixel Blue (`#1A73E8` / `#4285F4`) accents.
- **Full Embedded JetBrains Mono Typography:** Self-contained `JetBrains Mono` (Regular, SemiBold, Bold) loaded directly from memory via DirectWrite—zero font installation required, with rock-steady tabular timestamps.
- **v3 Balanced Header & Unconstrained Floating Sliders:** `84 × 84` rounded cover art on the left, middle-aligned with Song Title, `Artist · Album`, and live audio spec pill (`FLAC · 24-bit · 48 kHz · 1411 kbps`). Flush-left **Speed (`0.25×`–`2.0×`)** and flush-right **Volume** icons reveal native floating horizontal slider popovers that extend freely outside the app edges without stealing focus or breaking Acrylic.
- **Clean Window Lifecycle:**
  - Minimal `−` and `×` buttons + `Esc` / `Alt+F4` (clicking outside won't interrupt playback).
  - **Auto-closes cleanly on track completion (EOF)** leaving zero background process behind.
  - **Single-instance handoff:** Opening a second file seamlessly replaces the playing track in the existing card.
  - **Drag & drop** any audio file onto the popup to switch tracks instantly.
- **Native Windows SMTC Integration:** Cover art, metadata, timeline, and hardware media keys appear in Windows 11's Quick Settings media card and lock screen.
- **Reversible "Open with" Registration:** Zero-admin `HKCU` registration via `Register_OpenWith.bat` / `Unregister_OpenWith.bat`.

## Keyboard Shortcuts
| Key | Action |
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

## Zero-Local-Setup Cloud Builds
This repository compiles automatically on GitHub Actions (`windows-latest`):
1. Push to `main` (or trigger **Build Boring Audio Player** manually in the **Actions** tab) to download the portable `.zip` artifact.
2. Push a version tag like `v1.4.0` (or check the draft release option on manual run) to generate a **GitHub Draft Release** automatically.
