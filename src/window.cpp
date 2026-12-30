#include "window.h"

#include <algorithm>
#include <cwctype>
#include <filesystem>
#include <fstream>

#include <commdlg.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <windowsx.h>

#include <algorithm>
#include <cmath>
#include <vector>

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif

#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif

#ifndef DWMWA_CAPTION_COLOR
#define DWMWA_CAPTION_COLOR 35
#endif

#ifndef DWMWA_SYSTEMBACKDROP_TYPE
#define DWMWA_SYSTEMBACKDROP_TYPE 38
#endif

#ifndef DWMWA_COLOR_NONE
#define DWMWA_COLOR_NONE 0xFFFFFFFE
#endif

namespace {
constexpr DWORD kDwmwcpRound = 2;
constexpr DWORD kDwmsbtTransientWindow = 3; // Windows 11 Acrylic backdrop

enum ContextMenuId : UINT {
    IDM_THEME_SYSTEM = 1011,
    IDM_THEME_DARK = 1012,
    IDM_THEME_LIGHT = 1013,
    IDM_RESET_SPEED = 1020,
    IDM_OPEN_FILE = 1021,
};
} // namespace

PopupWindow::~PopupWindow() {
    smtc_.shutdown();
    audio_.shutdown();
}

bool PopupWindow::promptForAudioFile(HWND owner, std::wstring& outPath) {
    wchar_t fileBuf[4096] = {};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner;
    ofn.lpstrFilter =
        L"Audio Files\0*.flac;*.alac;*.m4a;*.mp3;*.opus;*.ogg;*.oga;*.wav;*.aac;*.mka;*.ac3;*.eac3;*.dts;*.ape;*.wv;*.aiff;*.aif;*.wma;*.mp2;*.mpc;*.tta;*.dsf;*.dff;*.webm;*.caf\0"
        L"All Files (*.*)\0*.*\0";
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = _countof(fileBuf);
    ofn.lpstrTitle = L"Boring Audio Player - Open Audio File";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;

    if (GetOpenFileNameW(&ofn)) {
        outPath = fileBuf;
        return true;
    }
    return false;
}

bool PopupWindow::create(HINSTANCE hInstance, const std::wstring& initialFilePath) {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = &PopupWindow::wndProc;
    wc.hInstance = hInstance;
    wc.hIcon = LoadIconW(hInstance, MAKEINTRESOURCEW(101));
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kWindowClass;
    RegisterClassExW(&wc);

    WNDCLASSEXW pwc{};
    pwc.cbSize = sizeof(pwc);
    pwc.style = CS_HREDRAW | CS_VREDRAW;
    pwc.lpfnWndProc = &PopupWindow::popoverWndProc;
    pwc.hInstance = hInstance;
    pwc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    pwc.lpszClassName = kPopoverClass;
    RegisterClassExW(&pwc);

    hwnd_ = CreateWindowExW(
        WS_EX_NOREDIRECTIONBITMAP | WS_EX_APPWINDOW,
        kWindowClass,
        L"Boring Audio Player",
        WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_SYSMENU,
        CW_USEDEFAULT, CW_USEDEFAULT, 384, 200,
        nullptr, nullptr, hInstance, this);

    if (!hwnd_) {
        return false;
    }

    popoverHwnd_ = CreateWindowExW(
        WS_EX_NOREDIRECTIONBITMAP | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        kPopoverClass,
        L"",
        WS_POPUP | WS_THICKFRAME,
        0, 0, 156, 34,
        hwnd_, nullptr, hInstance, this);

    UINT dpi = GetDpiForWindow(hwnd_);
    dpiScale_ = (dpi > 0) ? (static_cast<float>(dpi) / 96.0f) : 1.0f;

    positionOnActiveMonitor();
    updateThemeFromRegistry();
    applyDwmStyling(hwnd_, true);
    if (popoverHwnd_) {
        applyDwmStyling(popoverHwnd_, false);
    }

    if (!renderer_.initialize(hwnd_, popoverHwnd_, dpiScale_)) {
        MessageBoxW(hwnd_, L"Failed to initialize Direct2D/DirectComposition renderer.", L"Boring Audio Player", MB_ICONERROR);
        return false;
    }

    std::wstring mpvError;
    if (!audio_.initialize(hwnd_, WM_APP_MPV_WAKEUP, mpvError)) {
        MessageBoxW(hwnd_, mpvError.c_str(), L"Boring Audio Player", MB_ICONERROR);
        return false;
    }

    smtc_.initialize(hwnd_, WM_APP_SMTC_CMD);
    DragAcceptFiles(hwnd_, TRUE);

    ShowWindow(hwnd_, SW_SHOWNORMAL);
    UpdateWindow(hwnd_);
    SetForegroundWindow(hwnd_);

    openTrack(initialFilePath);
    return true;
}

void PopupWindow::positionOnActiveMonitor() {
    POINT cursor{};
    GetCursorPos(&cursor);
    HMONITOR mon = MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    GetMonitorInfoW(mon, &mi);

    int w = static_cast<int>(std::lround(Renderer::kCardWidth * dpiScale_));
    int h = static_cast<int>(std::lround(Renderer::kCardHeight * dpiScale_));
    int x = mi.rcWork.left + ((mi.rcWork.right - mi.rcWork.left) - w) / 2;
    int y = mi.rcWork.top + ((mi.rcWork.bottom - mi.rcWork.top) - h) / 2;

    SetWindowPos(hwnd_, nullptr, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

void PopupWindow::updateThemeFromRegistry() {
    if (themeMode_ == ThemeMode::Dark) {
        darkMode_ = true;
    } else if (themeMode_ == ThemeMode::Light) {
        darkMode_ = false;
    } else {
        DWORD lightTheme = 0;
        DWORD size = sizeof(lightTheme);
        LSTATUS res = RegGetValueW(
            HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
            L"AppsUseLightTheme",
            RRF_RT_REG_DWORD,
            nullptr,
            &lightTheme,
            &size);
        darkMode_ = (res != ERROR_SUCCESS) ? true : (lightTheme == 0);
    }
    ui_.darkMode = darkMode_;
}

void PopupWindow::applyDwmStyling(HWND targetHwnd, bool isMainWindow) {
    if (!targetHwnd) return;

    MARGINS margins{ -1, -1, -1, -1 };
    DwmExtendFrameIntoClientArea(targetHwnd, &margins);

    BOOL darkVal = darkMode_ ? TRUE : FALSE;
    DwmSetWindowAttribute(targetHwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &darkVal, sizeof(darkVal));

    DWORD cornerPref = kDwmwcpRound;
    DwmSetWindowAttribute(targetHwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &cornerPref, sizeof(cornerPref));

    COLORREF captionNone = DWMWA_COLOR_NONE;
    DwmSetWindowAttribute(targetHwnd, DWMWA_CAPTION_COLOR, &captionNone, sizeof(captionNone));

    DWORD backdrop = kDwmsbtTransientWindow;
    HRESULT hr = DwmSetWindowAttribute(targetHwnd, DWMWA_SYSTEMBACKDROP_TYPE, &backdrop, sizeof(backdrop));
    if (isMainWindow) {
        acrylicActive_ = SUCCEEDED(hr);
        ui_.acrylicActive = acrylicActive_;
    }

    SetWindowPos(targetHwnd, nullptr, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

void PopupWindow::updatePopoverPosition() {
    if (!popoverHwnd_ || ui_.activePopover == PopoverKind::None) return;

    RECT mainRc{};
    GetWindowRect(hwnd_, &mainRc);

    float anchorDipX = (ui_.activePopover == PopoverKind::Speed)
        ? Renderer::kSpeedCenterX
        : Renderer::kVolumeCenterX;

    int popW = static_cast<int>(std::lround(Renderer::kPopoverWidth * dpiScale_));
    int popH = static_cast<int>(std::lround(Renderer::kPopoverHeight * dpiScale_));

    int anchorScreenX = mainRc.left + static_cast<int>(std::lround(anchorDipX * dpiScale_));
    int popX = anchorScreenX - popW / 2;
    int popY = mainRc.top + static_cast<int>(std::lround(Renderer::kPopoverBottomY * dpiScale_)) - popH;

    HMONITOR mon = MonitorFromWindow(hwnd_, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(mon, &mi)) {
        popX = std::clamp(popX, static_cast<int>(mi.rcWork.left) + 4, static_cast<int>(mi.rcWork.right) - popW - 4);
        popY = std::clamp(popY, static_cast<int>(mi.rcWork.top) + 4, static_cast<int>(mi.rcWork.bottom) - popH - 4);
    }

    SetWindowPos(popoverHwnd_, HWND_TOP, popX, popY, popW, popH,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

void PopupWindow::showPopover(PopoverKind kind, bool autoHideFlash) {
    if (!popoverHwnd_ || kind == PopoverKind::None) {
        hidePopover();
        return;
    }

    ui_.activePopover = kind;
    ui_.popoverSliderHovered = false;
    KillTimer(hwnd_, kTimerHidePopover);
    if (autoHideFlash) {
        SetTimer(hwnd_, kTimerHidePopover, 1600, nullptr);
    }

    updatePopoverPosition();
    renderer_.render(ui_);
    renderer_.renderPopover(ui_);
}

void PopupWindow::hidePopover() {
    KillTimer(hwnd_, kTimerHidePopover);
    if (ui_.activePopover == PopoverKind::None) return;

    ui_.activePopover = PopoverKind::None;
    ui_.popoverSliderHovered = false;
    ui_.scrubbingVolume = false;
    ui_.scrubbingSpeed = false;
    if (popoverHwnd_) {
        ShowWindow(popoverHwnd_, SW_HIDE);
    }
    renderer_.render(ui_);
}

void PopupWindow::showContextMenu(int screenX, int screenY) {
    hidePopover();

    HMENU menu = CreatePopupMenu();
    if (!menu) return;

    AppendMenuW(menu, MF_STRING | (themeMode_ == ThemeMode::System ? MF_CHECKED : 0),
                IDM_THEME_SYSTEM, L"Theme: Follow Windows");
    AppendMenuW(menu, MF_STRING | (themeMode_ == ThemeMode::Dark ? MF_CHECKED : 0),
                IDM_THEME_DARK, L"Theme: Dark");
    AppendMenuW(menu, MF_STRING | (themeMode_ == ThemeMode::Light ? MF_CHECKED : 0),
                IDM_THEME_LIGHT, L"Theme: Light");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, IDM_RESET_SPEED, L"Reset Speed to 1.0\u00D7  (Backspace)");
    AppendMenuW(menu, MF_STRING, IDM_OPEN_FILE, L"Open Audio File...  (Ctrl+O)");

    UINT cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, screenX, screenY, 0, hwnd_, nullptr);
    DestroyMenu(menu);

    switch (cmd) {
    case IDM_THEME_SYSTEM:
        themeMode_ = ThemeMode::System;
        updateThemeFromRegistry();
        applyDwmStyling(hwnd_, true);
        applyDwmStyling(popoverHwnd_, false);
        renderer_.render(ui_);
        break;
    case IDM_THEME_DARK:
        themeMode_ = ThemeMode::Dark;
        updateThemeFromRegistry();
        applyDwmStyling(hwnd_, true);
        applyDwmStyling(popoverHwnd_, false);
        renderer_.render(ui_);
        break;
    case IDM_THEME_LIGHT:
        themeMode_ = ThemeMode::Light;
        updateThemeFromRegistry();
        applyDwmStyling(hwnd_, true);
        applyDwmStyling(popoverHwnd_, false);
        renderer_.render(ui_);
        break;
    case IDM_RESET_SPEED:
        audio_.setSpeed(1.0);
        syncUiAndRedraw();
        break;
    case IDM_OPEN_FILE: {
        std::wstring path;
        if (promptForAudioFile(hwnd_, path)) {
            openTrack(path);
        }
        break;
    }
    default:
        break;
    }
}

void PopupWindow::refreshMetadataDisplay() {
    ui_.title = metadata_.title;

    if (!metadata_.artist.empty() && !metadata_.album.empty()) {
        ui_.subtitle = metadata_.artist + L" \u00B7 " + metadata_.album;
    } else if (!metadata_.artist.empty()) {
        ui_.subtitle = metadata_.artist;
    } else if (!metadata_.album.empty()) {
        ui_.subtitle = metadata_.album;
    } else {
        ui_.subtitle = L"Unknown Artist";
    }

    const auto& st = audio_.state();
    int sampleRate = (metadata_.sampleRateHz > 0) ? metadata_.sampleRateHz : st.mpvSampleRateHz;
    int bitrate = (metadata_.bitrateKbps > 0) ? metadata_.bitrateKbps : st.mpvBitrateKbps;

    ui_.techInfoLine = metadata::buildTechInfoLine(
        metadata_.formatLabel,
        metadata_.bitsPerSample,
        sampleRate,
        bitrate);
    ui_.qualityBadge = metadata::buildQualityBadge(
        metadata_.formatLabel,
        metadata_.bitsPerSample,
        sampleRate,
        bitrate);
}

bool PopupWindow::isPlaylistFile(const std::wstring& filePath) const {
    std::wstring ext = std::filesystem::path(filePath).extension().wstring();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](wchar_t ch) {
        return static_cast<wchar_t>(std::towlower(ch));
    });
    return ext == L".m3u" || ext == L".m3u8";
}

std::vector<std::wstring> PopupWindow::parsePlaylist(const std::wstring& playlistPath) const {
    std::vector<std::wstring> entries;
    std::ifstream in(std::filesystem::path(playlistPath), std::ios::binary);
    if (!in.is_open()) {
        return entries;
    }

    std::string raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    // Strip UTF-8 BOM if present
    if (raw.size() >= 3 &&
        static_cast<unsigned char>(raw[0]) == 0xEF &&
        static_cast<unsigned char>(raw[1]) == 0xBB &&
        static_cast<unsigned char>(raw[2]) == 0xBF) {
        raw.erase(0, 3);
    }

    const std::filesystem::path baseDir = std::filesystem::path(playlistPath).parent_path();
    const bool isM3u8 = std::filesystem::path(playlistPath).extension().wstring() == L".m3u8" ||
                        std::filesystem::path(playlistPath).extension().wstring() == L".M3U8";

    auto decodeLine = [&](const std::string& line) -> std::wstring {
        if (line.empty()) return {};
        UINT cp = isM3u8 ? CP_UTF8 : CP_UTF8;
        int len = MultiByteToWideChar(cp, MB_ERR_INVALID_CHARS, line.data(), static_cast<int>(line.size()), nullptr, 0);
        if (len <= 0) {
            cp = CP_ACP;
            len = MultiByteToWideChar(cp, 0, line.data(), static_cast<int>(line.size()), nullptr, 0);
        }
        if (len <= 0) return {};
        std::wstring out(len, L'\0');
        MultiByteToWideChar(cp, 0, line.data(), static_cast<int>(line.size()), out.data(), len);
        return out;
    };

    size_t pos = 0;
    while (pos <= raw.size()) {
        size_t nl = raw.find('\n', pos);
        std::string line = (nl == std::string::npos) ? raw.substr(pos) : raw.substr(pos, nl - pos);
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        // Trim leading/trailing whitespace
        size_t start = line.find_first_not_of(" \t");
        if (start != std::string::npos) {
            size_t end = line.find_last_not_of(" \t");
            line = line.substr(start, end - start + 1);
            if (!line.empty() && line[0] != '#') {
                std::wstring wline = decodeLine(line);
                if (!wline.empty()) {
                    std::filesystem::path p(wline);
                    if (p.is_relative()) {
                        p = baseDir / p;
                    }
                    std::error_code ec;
                    if (std::filesystem::exists(p, ec) && !std::filesystem::is_directory(p, ec)) {
                        entries.push_back(std::filesystem::weakly_canonical(p, ec).wstring());
                    }
                }
            }
        }
        if (nl == std::string::npos) break;
        pos = nl + 1;
    }
    return entries;
}

void PopupWindow::openTrack(const std::wstring& filePath) {
    queue_.clear();
    if (isPlaylistFile(filePath)) {
        queue_ = parsePlaylist(filePath);
    } else {
        queue_.push_back(filePath);
    }
    if (queue_.empty()) {
        MessageBoxW(hwnd_, L"No playable tracks were found in this playlist.", L"Boring Audio Player", MB_ICONINFORMATION);
        return;
    }
    lastEnqueueTick_ = GetTickCount64();
    startQueueTrack(0);
}

void PopupWindow::handleIncomingFile(const std::wstring& filePath) {
    constexpr ULONGLONG kBurstWindowMs = 800;
    const ULONGLONG now = GetTickCount64();
    if (!queue_.empty() && (now - lastEnqueueTick_ <= kBurstWindowMs)) {
        if (isPlaylistFile(filePath)) {
            auto pl = parsePlaylist(filePath);
            queue_.insert(queue_.end(), pl.begin(), pl.end());
        } else {
            queue_.push_back(filePath);
        }
        lastEnqueueTick_ = now;
        ui_.queueIndex = queueIndex_;
        ui_.queueTotal = queue_.size();
        renderer_.render(ui_);
    } else {
        openTrack(filePath);
    }
}

void PopupWindow::startQueueTrack(size_t index) {
    if (index >= queue_.size()) {
        DestroyWindow(hwnd_);
        return;
    }
    queueIndex_ = index;
    const std::wstring& filePath = queue_[queueIndex_];

    hidePopover();
    metadata_ = metadata::extractFromFile(filePath);

    ui_.position = 0.0;
    ui_.duration = metadata_.durationSeconds;
    ui_.paused = false;
    ui_.speed = 1.0;
    ui_.queueIndex = queueIndex_;
    ui_.queueTotal = queue_.size();

    if (!metadata_.coverArt.empty()) {
        renderer_.setAlbumArt(metadata_.coverArt);
    } else {
        renderer_.clearAlbumArt();
    }

    std::wstring winTitle = metadata_.title.empty() ? L"Boring Audio Player" : (metadata_.title + L" - Boring Audio Player");
    SetWindowTextW(hwnd_, winTitle.c_str());

    smtc_.updateMetadata(metadata_.title, metadata_.artist, metadata_.album, metadata_.coverArt);
    smtc_.updatePlaybackState(true);
    if (metadata_.durationSeconds > 0.0) {
        smtc_.updateTimeline(0.0, metadata_.durationSeconds, true);
    }

    audio_.loadFile(filePath);
    refreshMetadataDisplay();
    renderer_.render(ui_);
}

void PopupWindow::syncUiAndRedraw() {
    const auto& st = audio_.state();
    ui_.position = st.position;
    if (st.duration > 0.0) {
        ui_.duration = st.duration;
    }
    ui_.volume = st.volume;
    ui_.speed = st.speed;
    ui_.paused = st.paused;
    ui_.muted = st.muted;
    ui_.darkMode = darkMode_;
    ui_.acrylicActive = acrylicActive_;

    smtc_.updatePlaybackState(!st.paused);
    smtc_.updateTimeline(ui_.position, ui_.duration, false);

    renderer_.render(ui_);
    if (ui_.activePopover != PopoverKind::None) {
        renderer_.renderPopover(ui_);
    }
}

void PopupWindow::handleMpvEvents() {
    audio_.processEvents(
        [this]() { syncUiAndRedraw(); },
        [this]() {
            const auto& st = audio_.state();
            bool tagsChanged = false;
            if (metadata_.artist.empty() && !st.mpvArtist.empty()) {
                metadata_.artist = st.mpvArtist;
                tagsChanged = true;
            }
            if (metadata_.album.empty() && !st.mpvAlbum.empty()) {
                metadata_.album = st.mpvAlbum;
                tagsChanged = true;
            }
            refreshMetadataDisplay();
            if (tagsChanged) {
                smtc_.updateMetadata(metadata_.title, metadata_.artist, metadata_.album, metadata_.coverArt);
            }
            renderer_.render(ui_);
        },
        [this]() {
            if (queueIndex_ + 1 < queue_.size()) {
                startQueueTrack(queueIndex_ + 1);
            } else {
                DestroyWindow(hwnd_);
            }
        },
        [this](const std::wstring& err) {
            MessageBoxW(hwnd_, err.c_str(), L"Boring Audio Player", MB_ICONERROR);
            DestroyWindow(hwnd_);
        });
}

void PopupWindow::handleSmtcCommand(SmtcCommand cmd) {
    switch (cmd) {
    case SmtcCommand::Play:
        audio_.setPaused(false);
        syncUiAndRedraw();
        break;
    case SmtcCommand::Pause:
        audio_.setPaused(true);
        syncUiAndRedraw();
        break;
    case SmtcCommand::Stop:
        audio_.stop();
        DestroyWindow(hwnd_);
        break;
    }
}

int PopupWindow::runMessageLoop() {
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}

LRESULT CALLBACK PopupWindow::wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    PopupWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = static_cast<PopupWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<PopupWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }

    if (self) {
        return self->handleMessage(msg, wParam, lParam);
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT CALLBACK PopupWindow::popoverWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    PopupWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = static_cast<PopupWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->popoverHwnd_ = hwnd;
    } else {
        self = reinterpret_cast<PopupWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }

    if (self) {
        return self->handlePopoverMessage(msg, wParam, lParam);
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT PopupWindow::handlePopoverMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_NCCALCSIZE:
        return 0;

    case WM_NCHITTEST:
        return HTCLIENT;

    case WM_ERASEBKGND:
        return 1;

    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;

    case WM_PAINT: {
        PAINTSTRUCT ps{};
        BeginPaint(popoverHwnd_, &ps);
        renderer_.renderPopover(ui_);
        EndPaint(popoverHwnd_, &ps);
        return 0;
    }

    case WM_LBUTTONDOWN: {
        KillTimer(hwnd_, kTimerHidePopover);
        float dipX = static_cast<float>(GET_X_LPARAM(lParam)) / dpiScale_;
        float dipY = static_cast<float>(GET_Y_LPARAM(lParam)) / dpiScale_;

        if (renderer_.hitTestPopoverSlider(dipX, dipY)) {
            SetCapture(popoverHwnd_);
            if (ui_.activePopover == PopoverKind::Speed) {
                ui_.scrubbingSpeed = true;
                double sp = renderer_.popoverSpeedFromX(dipX);
                audio_.setSpeed(sp);
                ui_.speed = audio_.state().speed;
            } else if (ui_.activePopover == PopoverKind::Volume) {
                ui_.scrubbingVolume = true;
                double vol = renderer_.popoverVolumeRatioFromX(dipX) * 100.0;
                audio_.setVolume(vol);
                ui_.volume = vol;
                ui_.muted = false;
            }
            renderer_.render(ui_);
            renderer_.renderPopover(ui_);
        }
        return 0;
    }

    case WM_MOUSEMOVE: {
        if (!trackingPopoverMouse_) {
            TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, popoverHwnd_, 0 };
            TrackMouseEvent(&tme);
            trackingPopoverMouse_ = true;
        }

        float dipX = static_cast<float>(GET_X_LPARAM(lParam)) / dpiScale_;
        float dipY = static_cast<float>(GET_Y_LPARAM(lParam)) / dpiScale_;

        if (ui_.scrubbingSpeed) {
            double sp = renderer_.popoverSpeedFromX(dipX);
            audio_.setSpeed(sp);
            ui_.speed = audio_.state().speed;
            renderer_.render(ui_);
            renderer_.renderPopover(ui_);
            return 0;
        }
        if (ui_.scrubbingVolume) {
            double vol = renderer_.popoverVolumeRatioFromX(dipX) * 100.0;
            audio_.setVolume(vol);
            ui_.volume = vol;
            ui_.muted = false;
            renderer_.render(ui_);
            renderer_.renderPopover(ui_);
            return 0;
        }

        bool overSlider = renderer_.hitTestPopoverSlider(dipX, dipY);
        if (overSlider != ui_.popoverSliderHovered) {
            ui_.popoverSliderHovered = overSlider;
            SetCursor(LoadCursorW(nullptr, overSlider ? IDC_HAND : IDC_ARROW));
            renderer_.renderPopover(ui_);
        }
        return 0;
    }

    case WM_MOUSELEAVE: {
        trackingPopoverMouse_ = false;
        if (ui_.popoverSliderHovered) {
            ui_.popoverSliderHovered = false;
            renderer_.renderPopover(ui_);
        }
        return 0;
    }

    case WM_LBUTTONUP: {
        if (ui_.scrubbingSpeed || ui_.scrubbingVolume) {
            ui_.scrubbingSpeed = false;
            ui_.scrubbingVolume = false;
            ReleaseCapture();
            renderer_.renderPopover(ui_);
        }
        return 0;
    }

    case WM_RBUTTONUP: {
        if (ui_.activePopover == PopoverKind::Speed) {
            audio_.setSpeed(1.0);
            syncUiAndRedraw();
        } else if (ui_.activePopover == PopoverKind::Volume) {
            audio_.toggleMute();
            syncUiAndRedraw();
        }
        return 0;
    }

    case WM_MOUSEWHEEL: {
        short delta = GET_WHEEL_DELTA_WPARAM(wParam);
        if (ui_.activePopover == PopoverKind::Speed) {
            audio_.adjustSpeed(delta > 0 ? 0.05 : -0.05);
            syncUiAndRedraw();
        } else {
            audio_.adjustVolume(delta > 0 ? 5.0 : -5.0);
            syncUiAndRedraw();
        }
        return 0;
    }
    }

    return DefWindowProcW(popoverHwnd_, msg, wParam, lParam);
}

LRESULT PopupWindow::handleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_NCCALCSIZE:
        return 0;

    case WM_NCHITTEST:
        return HTCLIENT;

    case WM_ERASEBKGND:
        return 1;

    case WM_MOVE:
        if (ui_.activePopover != PopoverKind::None) {
            updatePopoverPosition();
        }
        return 0;

    case WM_SIZE:
        if (wParam == SIZE_MINIMIZED) {
            hidePopover();
        }
        return 0;

    case WM_ACTIVATE: {
        if (LOWORD(wParam) == WA_INACTIVE) {
            HWND activated = reinterpret_cast<HWND>(lParam);
            if (activated != popoverHwnd_ && !ui_.scrubbingSpeed && !ui_.scrubbingVolume) {
                hidePopover();
            }
        }
        return 0;
    }

    case WM_TIMER:
        if (wParam == kTimerHidePopover) {
            KillTimer(hwnd_, kTimerHidePopover);
            if (!ui_.scrubbingVolume && !ui_.scrubbingSpeed && ui_.activePopover != PopoverKind::None) {
                hidePopover();
            }
            return 0;
        }
        break;

    case WM_APP_MPV_WAKEUP:
        handleMpvEvents();
        return 0;

    case WM_APP_SMTC_CMD:
        handleSmtcCommand(static_cast<SmtcCommand>(wParam));
        return 0;

    case WM_COPYDATA: {
        auto* cds = reinterpret_cast<COPYDATASTRUCT*>(lParam);
        if (cds && cds->dwData == kCopyDataOpenFile && cds->lpData && cds->cbData >= sizeof(wchar_t)) {
            std::wstring newPath(
                static_cast<const wchar_t*>(cds->lpData),
                cds->cbData / sizeof(wchar_t));
            while (!newPath.empty() && newPath.back() == L'\0') {
                newPath.pop_back();
            }
            if (!newPath.empty()) {
                if (IsIconic(hwnd_)) {
                    ShowWindow(hwnd_, SW_RESTORE);
                }
                SetForegroundWindow(hwnd_);
                handleIncomingFile(newPath);
            }
            return TRUE;
        }
        return FALSE;
    }

    case WM_DROPFILES: {
        HDROP drop = reinterpret_cast<HDROP>(wParam);
        UINT count = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
        if (count > 0) {
            queue_.clear();
            for (UINT i = 0; i < count; ++i) {
                UINT len = DragQueryFileW(drop, i, nullptr, 0);
                if (len > 0) {
                    std::wstring path(len, L'\0');
                    DragQueryFileW(drop, i, path.data(), len + 1);
                    if (isPlaylistFile(path)) {
                        auto pl = parsePlaylist(path);
                        queue_.insert(queue_.end(), pl.begin(), pl.end());
                    } else {
                        queue_.push_back(path);
                    }
                }
            }
            if (!queue_.empty()) {
                lastEnqueueTick_ = GetTickCount64();
                startQueueTrack(0);
            }
        }
        DragFinish(drop);
        return 0;
    }

    case WM_SETTINGCHANGE: {
        updateThemeFromRegistry();
        applyDwmStyling(hwnd_, true);
        applyDwmStyling(popoverHwnd_, false);
        renderer_.render(ui_);
        if (ui_.activePopover != PopoverKind::None) {
            renderer_.renderPopover(ui_);
        }
        return 0;
    }

    case WM_DPICHANGED: {
        UINT newDpi = HIWORD(wParam);
        dpiScale_ = (newDpi > 0) ? (static_cast<float>(newDpi) / 96.0f) : 1.0f;
        auto* suggested = reinterpret_cast<RECT*>(lParam);
        int w = static_cast<int>(std::lround(Renderer::kCardWidth * dpiScale_));
        int h = static_cast<int>(std::lround(Renderer::kCardHeight * dpiScale_));
        int pw = static_cast<int>(std::lround(Renderer::kPopoverWidth * dpiScale_));
        int ph = static_cast<int>(std::lround(Renderer::kPopoverHeight * dpiScale_));
        SetWindowPos(hwnd_, nullptr, suggested->left, suggested->top, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
        renderer_.resize(static_cast<UINT>(w), static_cast<UINT>(h),
                         static_cast<UINT>(pw), static_cast<UINT>(ph), dpiScale_);
        renderer_.render(ui_);
        if (ui_.activePopover != PopoverKind::None) {
            updatePopoverPosition();
            renderer_.renderPopover(ui_);
        }
        return 0;
    }

    case WM_PAINT: {
        PAINTSTRUCT ps{};
        BeginPaint(hwnd_, &ps);
        renderer_.render(ui_);
        EndPaint(hwnd_, &ps);
        return 0;
    }

    case WM_RBUTTONUP: {
        float dipX = static_cast<float>(GET_X_LPARAM(lParam)) / dpiScale_;
        float dipY = static_cast<float>(GET_Y_LPARAM(lParam)) / dpiScale_;
        UiHit hit = renderer_.hitTest(dipX, dipY);

        if (hit == UiHit::VolumeBtn) {
            audio_.toggleMute();
            syncUiAndRedraw();
            return 0;
        }
        if (hit == UiHit::SpeedBtn) {
            audio_.setSpeed(1.0);
            syncUiAndRedraw();
            return 0;
        }

        POINT pt{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        ClientToScreen(hwnd_, &pt);
        showContextMenu(pt.x, pt.y);
        return 0;
    }

    case WM_MOUSEMOVE: {
        if (!trackingMouse_) {
            TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, hwnd_, 0 };
            TrackMouseEvent(&tme);
            trackingMouse_ = true;
        }

        float dipX = static_cast<float>(GET_X_LPARAM(lParam)) / dpiScale_;
        float dipY = static_cast<float>(GET_Y_LPARAM(lParam)) / dpiScale_;

        if (ui_.scrubbingSeek) {
            double target = renderer_.seekRatioFromX(dipX) * ui_.duration;
            audio_.seekAbsolute(target);
            ui_.position = target;
            smtc_.updateTimeline(ui_.position, ui_.duration, true);
            renderer_.render(ui_);
            return 0;
        }

        UiHit hit = renderer_.hitTest(dipX, dipY);
        if (hit != ui_.hovered) {
            ui_.hovered = hit;
            bool interactive = (hit != UiHit::None && hit != UiHit::DragArea);
            SetCursor(LoadCursorW(nullptr, interactive ? IDC_HAND : IDC_ARROW));
            renderer_.render(ui_);
        }
        return 0;
    }

    case WM_MOUSELEAVE: {
        trackingMouse_ = false;
        if (ui_.hovered != UiHit::None) {
            ui_.hovered = UiHit::None;
            renderer_.render(ui_);
        }
        return 0;
    }

    case WM_LBUTTONDOWN: {
        float dipX = static_cast<float>(GET_X_LPARAM(lParam)) / dpiScale_;
        float dipY = static_cast<float>(GET_Y_LPARAM(lParam)) / dpiScale_;
        UiHit hit = renderer_.hitTest(dipX, dipY);

        if (hit != UiHit::SpeedBtn && hit != UiHit::VolumeBtn && ui_.activePopover != PopoverKind::None) {
            hidePopover();
        }

        switch (hit) {
        case UiHit::CloseBtn:
            DestroyWindow(hwnd_);
            return 0;
        case UiHit::MinimizeBtn:
            ShowWindow(hwnd_, SW_MINIMIZE);
            return 0;
        case UiHit::SeekBar:
            if (ui_.duration > 0.0) {
                ui_.scrubbingSeek = true;
                SetCapture(hwnd_);
                double target = renderer_.seekRatioFromX(dipX) * ui_.duration;
                audio_.seekAbsolute(target);
                ui_.position = target;
                smtc_.updateTimeline(ui_.position, ui_.duration, true);
                renderer_.render(ui_);
            }
            return 0;
        case UiHit::TechPill:
            ui_.showTechDetails = !ui_.showTechDetails;
            renderer_.render(ui_);
            return 0;
        case UiHit::SpeedBtn:
            if (ui_.activePopover == PopoverKind::Speed) {
                hidePopover();
            } else {
                showPopover(PopoverKind::Speed, false);
            }
            return 0;
        case UiHit::SeekBack10Btn:
            audio_.seekRelative(-10.0);
            renderer_.render(ui_);
            return 0;
        case UiHit::PlayPauseBtn:
            audio_.togglePause();
            syncUiAndRedraw();
            return 0;
        case UiHit::SeekFwd10Btn:
            audio_.seekRelative(10.0);
            renderer_.render(ui_);
            return 0;
        case UiHit::VolumeBtn:
            if (ui_.activePopover == PopoverKind::Volume) {
                hidePopover();
            } else {
                showPopover(PopoverKind::Volume, false);
            }
            return 0;
        case UiHit::DragArea:
            ReleaseCapture();
            SendMessageW(hwnd_, WM_NCLBUTTONDOWN, HTCAPTION, 0);
            return 0;
        default:
            return 0;
        }
    }

    case WM_LBUTTONUP: {
        if (ui_.scrubbingSeek) {
            ui_.scrubbingSeek = false;
            ReleaseCapture();
            renderer_.render(ui_);
        }
        return 0;
    }

    case WM_MOUSEWHEEL: {
        short delta = GET_WHEEL_DELTA_WPARAM(wParam);
        audio_.adjustVolume(delta > 0 ? 5.0 : -5.0);
        showPopover(PopoverKind::Volume, true);
        syncUiAndRedraw();
        return 0;
    }

    case WM_KEYDOWN: {
        switch (wParam) {
        case VK_ESCAPE:
            if (ui_.activePopover != PopoverKind::None) {
                hidePopover();
            } else {
                DestroyWindow(hwnd_);
            }
            return 0;
        case VK_SPACE:
            audio_.togglePause();
            syncUiAndRedraw();
            return 0;
        case VK_LEFT:
            audio_.seekRelative(-10.0);
            return 0;
        case VK_RIGHT:
            audio_.seekRelative(10.0);
            return 0;
        case VK_UP:
            audio_.adjustVolume(5.0);
            showPopover(PopoverKind::Volume, true);
            syncUiAndRedraw();
            return 0;
        case VK_DOWN:
            audio_.adjustVolume(-5.0);
            showPopover(PopoverKind::Volume, true);
            syncUiAndRedraw();
            return 0;
        case VK_OEM_4: // '['
            audio_.adjustSpeed(-0.25);
            showPopover(PopoverKind::Speed, true);
            syncUiAndRedraw();
            return 0;
        case VK_OEM_6: // ']'
            audio_.adjustSpeed(0.25);
            showPopover(PopoverKind::Speed, true);
            syncUiAndRedraw();
            return 0;
        case VK_BACK:
            audio_.setSpeed(1.0);
            showPopover(PopoverKind::Speed, true);
            syncUiAndRedraw();
            return 0;
        case 'M':
            audio_.toggleMute();
            showPopover(PopoverKind::Volume, true);
            syncUiAndRedraw();
            return 0;
        case 'N':
            if (queueIndex_ + 1 < queue_.size()) {
                startQueueTrack(queueIndex_ + 1);
            }
            return 0;
        case 'P':
            if (queueIndex_ > 0) {
                startQueueTrack(queueIndex_ - 1);
            }
            return 0;
        case 'O':
            if (GetKeyState(VK_CONTROL) & 0x8000) {
                std::wstring path;
                if (promptForAudioFile(hwnd_, path)) {
                    openTrack(path);
                }
            }
            return 0;
        default:
            break;
        }
        break;
    }

    case WM_CLOSE:
        DestroyWindow(hwnd_);
        return 0;

    case WM_DESTROY:
        KillTimer(hwnd_, kTimerHidePopover);
        if (popoverHwnd_) {
            DestroyWindow(popoverHwnd_);
            popoverHwnd_ = nullptr;
        }
        smtc_.shutdown();
        audio_.shutdown();
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(hwnd_, msg, wParam, lParam);
}
