# Boring Audio Player

A tiny, fast, native **Windows 11** translucent popup audio player built with **C++20, Win32, Direct2D/DirectComposition, `libmpv`, and `TagLib`**—the desktop counterpart to [Boring Popup Player](https://github.com/ajay230ps/Boring-Popup-Player).

No library scanning. No playlists. No Electron or WebView2 bloat. Open an audio file from Windows File Explorer, listen, and it exits cleanly when the track finishes.

## Features
- **Universal Audio Codec Support:** Powered by bundled `libmpv` (FFmpeg + WASAPI) in isolated audio-only mode (`FLAC`, `ALAC`, `Opus`, `MP3`, `AAC`, `OGG`, `WAV`, `MKA`, `AC3/EAC3`, `DTS`, `APE`, `WavPack`, and more)—never touches your global `mpv.conf`.
- **Compact Native Windows 11 Acrylic Card (`384 × 200`):** True `DWMSBT_TRANSIENTWINDOW` frosted glass over DirectComposition, rounded corners, Per-Monitor V2 DPI scaling, automatic Windows Light/Dark mode (plus right-click toggle for System/Dark/Light), and Pixel Blue (`#1A73E8` / `#4285F4`) accents.
- **Hybrid Embedded Typography (`Google Sans Flex` + `Roboto Mono`):** Both open-source (SIL OFL 1.1) variable typefaces are embedded directly into `BoringAudioPlayer.exe` with zero font installation needed:
  - **Song Name, Artist & Album** render in **Google Sans Flex**.
  - **All UI Chrome** (Audio Spec Pill, Timestamps, `1.0×` Speed, `80%` Volume, `±10s`) renders in **Roboto Mono**.
- **Unconstrained Floating Sliders:** Flush-left **Speed (`0.25×`–`2.0×`)** and flush-right **Volume** icons reveal floating horizontal slider popovers that extend freely outside the app window without stealing focus or flattening Acrylic.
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
2. Push a version tag like `v1.4.2` (or check the draft release option on manual run) to generate a **GitHub Draft Release** automatically.
