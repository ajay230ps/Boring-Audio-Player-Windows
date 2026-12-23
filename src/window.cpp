#include "window.h"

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
constexpr DWORD kDwmsbtMainWindow = 2;      // Windows 11 Mica
constexpr DWORD kDwmsbtTransientWindow = 3; // Windows 11 Acrylic

enum ContextMenuId : UINT {
    IDM_BACKDROP_ACRYLIC = 1001,
    IDM_BACKDROP_MICA = 1002,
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

    // WS_POPUP | WS_THICKFRAME (WITHOUT WS_CAPTION!) gives genuine Windows 11 DWM Acrylic blur,
    // native rounded corners, and drop shadow while drawing ZERO duplicate OS caption buttons!
    hwnd_ = CreateWindowExW(
        WS_EX_NOREDIRECTIONBITMAP | WS_EX_APPWINDOW,
        kWindowClass,
        L"Boring Audio Player",
        WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_SYSMENU,
        CW_USEDEFAULT, CW_USEDEFAULT, 400, 412,
        nullptr, nullptr, hInstance, this);

    if (!hwnd_) {
        return false;
    }

    UINT dpi = GetDpiForWindow(hwnd_);
    dpiScale_ = (dpi > 0) ? (static_cast<float>(dpi) / 96.0f) : 1.0f;

    positionOnActiveMonitor();
    updateThemeFromRegistry();
    applyDwmStyling();

    if (!renderer_.initialize(hwnd_, dpiScale_)) {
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

void PopupWindow::applyDwmStyling() {
    MARGINS margins{ -1, -1, -1, -1 };
    DwmExtendFrameIntoClientArea(hwnd_, &margins);

    BOOL darkVal = darkMode_ ? TRUE : FALSE;
    DwmSetWindowAttribute(hwnd_, DWMWA_USE_IMMERSIVE_DARK_MODE, &darkVal, sizeof(darkVal));

    DWORD cornerPref = kDwmwcpRound;
    DwmSetWindowAttribute(hwnd_, DWMWA_WINDOW_CORNER_PREFERENCE, &cornerPref, sizeof(cornerPref));

    COLORREF captionNone = DWMWA_COLOR_NONE;
    DwmSetWindowAttribute(hwnd_, DWMWA_CAPTION_COLOR, &captionNone, sizeof(captionNone));

    DWORD backdrop = (backdropMode_ == BackdropMode::Mica) ? kDwmsbtMainWindow : kDwmsbtTransientWindow;
    HRESULT hr = DwmSetWindowAttribute(hwnd_, DWMWA_SYSTEMBACKDROP_TYPE, &backdrop, sizeof(backdrop));
    acrylicActive_ = SUCCEEDED(hr);
    ui_.acrylicActive = acrylicActive_;

    SetWindowPos(hwnd_, nullptr, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

void PopupWindow::showContextMenu(int screenX, int screenY) {
    HMENU menu = CreatePopupMenu();
    if (!menu) return;

    AppendMenuW(menu, MF_STRING | (backdropMode_ == BackdropMode::Acrylic ? MF_CHECKED : 0),
                IDM_BACKDROP_ACRYLIC, L"Backdrop: Acrylic (Frosted)");
    AppendMenuW(menu, MF_STRING | (backdropMode_ == BackdropMode::Mica ? MF_CHECKED : 0),
                IDM_BACKDROP_MICA, L"Backdrop: Mica (Wallpaper)");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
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
    case IDM_BACKDROP_ACRYLIC:
        backdropMode_ = BackdropMode::Acrylic;
        applyDwmStyling();
        renderer_.render(ui_);
        break;
    case IDM_BACKDROP_MICA:
        backdropMode_ = BackdropMode::Mica;
        applyDwmStyling();
        renderer_.render(ui_);
        break;
    case IDM_THEME_SYSTEM:
        themeMode_ = ThemeMode::System;
        updateThemeFromRegistry();
        applyDwmStyling();
        renderer_.render(ui_);
        break;
    case IDM_THEME_DARK:
        themeMode_ = ThemeMode::Dark;
        updateThemeFromRegistry();
        applyDwmStyling();
        renderer_.render(ui_);
        break;
    case IDM_THEME_LIGHT:
        themeMode_ = ThemeMode::Light;
        updateThemeFromRegistry();
        applyDwmStyling();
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
}

void PopupWindow::openTrack(const std::wstring& filePath) {
    metadata_ = metadata::extractFromFile(filePath);

    ui_.position = 0.0;
    ui_.duration = metadata_.durationSeconds;
    ui_.paused = false;
    ui_.speed = 1.0;
    ui_.speedPopoverOpen = false;
    ui_.volumePopoverOpen = false;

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
}

void PopupWindow::flashVolumePopover() {
    ui_.speedPopoverOpen = false;
    ui_.volumePopoverOpen = true;
    KillTimer(hwnd_, kTimerHideSpeedPopover);
    SetTimer(hwnd_, kTimerHideVolPopover, 1600, nullptr);
}

void PopupWindow::flashSpeedPopover() {
    ui_.volumePopoverOpen = false;
    ui_.speedPopoverOpen = true;
    KillTimer(hwnd_, kTimerHideVolPopover);
    SetTimer(hwnd_, kTimerHideSpeedPopover, 1600, nullptr);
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
            DestroyWindow(hwnd_);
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

LRESULT PopupWindow::handleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_NCCALCSIZE:
        return 0;

    case WM_NCHITTEST:
        return HTCLIENT;

    case WM_ERASEBKGND:
        return 1;

    case WM_TIMER:
        if (wParam == kTimerHideVolPopover) {
            KillTimer(hwnd_, kTimerHideVolPopover);
            if (!ui_.scrubbingVolume && ui_.volumePopoverOpen) {
                ui_.volumePopoverOpen = false;
                renderer_.render(ui_);
            }
            return 0;
        }
        if (wParam == kTimerHideSpeedPopover) {
            KillTimer(hwnd_, kTimerHideSpeedPopover);
            if (!ui_.scrubbingSpeed && ui_.speedPopoverOpen) {
                ui_.speedPopoverOpen = false;
                renderer_.render(ui_);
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
                openTrack(newPath);
            }
            return TRUE;
        }
        return FALSE;
    }

    case WM_DROPFILES: {
        HDROP drop = reinterpret_cast<HDROP>(wParam);
        UINT len = DragQueryFileW(drop, 0, nullptr, 0);
        if (len > 0) {
            std::wstring path(len, L'\0');
            DragQueryFileW(drop, 0, path.data(), len + 1);
            openTrack(path);
        }
        DragFinish(drop);
        return 0;
    }

    case WM_SETTINGCHANGE: {
        updateThemeFromRegistry();
        applyDwmStyling();
        renderer_.render(ui_);
        return 0;
    }

    case WM_DPICHANGED: {
        UINT newDpi = HIWORD(wParam);
        dpiScale_ = (newDpi > 0) ? (static_cast<float>(newDpi) / 96.0f) : 1.0f;
        auto* suggested = reinterpret_cast<RECT*>(lParam);
        int w = static_cast<int>(std::lround(Renderer::kCardWidth * dpiScale_));
        int h = static_cast<int>(std::lround(Renderer::kCardHeight * dpiScale_));
        SetWindowPos(hwnd_, nullptr, suggested->left, suggested->top, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
        renderer_.resize(static_cast<UINT>(w), static_cast<UINT>(h), dpiScale_);
        renderer_.render(ui_);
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
        UiHit hit = renderer_.hitTest(dipX, dipY, ui_.speedPopoverOpen, ui_.volumePopoverOpen);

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
        if (ui_.scrubbingVolume) {
            double vol = renderer_.volumeRatioFromX(dipX) * 100.0;
            audio_.setVolume(vol);
            ui_.volume = vol;
            ui_.muted = false;
            renderer_.render(ui_);
            return 0;
        }
        if (ui_.scrubbingSpeed) {
            double sp = renderer_.speedFromX(dipX);
            audio_.setSpeed(sp);
            ui_.speed = audio_.state().speed;
            renderer_.render(ui_);
            return 0;
        }

        UiHit hit = renderer_.hitTest(dipX, dipY, ui_.speedPopoverOpen, ui_.volumePopoverOpen);
        if (hit != ui_.hovered) {
            ui_.hovered = hit;
            bool interactive = (hit != UiHit::None && hit != UiHit::DragArea &&
                                hit != UiHit::SpeedPopoverBg && hit != UiHit::VolumePopoverBg);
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
        UiHit hit = renderer_.hitTest(dipX, dipY, ui_.speedPopoverOpen, ui_.volumePopoverOpen);

        // Close open popovers when clicking outside them
        if (ui_.speedPopoverOpen &&
            hit != UiHit::SpeedBtn && hit != UiHit::SpeedPopoverBg && hit != UiHit::SpeedSlider) {
            ui_.speedPopoverOpen = false;
            KillTimer(hwnd_, kTimerHideSpeedPopover);
        }
        if (ui_.volumePopoverOpen &&
            hit != UiHit::VolumeBtn && hit != UiHit::VolumePopoverBg && hit != UiHit::VolumeSlider) {
            ui_.volumePopoverOpen = false;
            KillTimer(hwnd_, kTimerHideVolPopover);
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
        case UiHit::SpeedBtn:
            KillTimer(hwnd_, kTimerHideSpeedPopover);
            ui_.speedPopoverOpen = !ui_.speedPopoverOpen;
            if (ui_.speedPopoverOpen) {
                ui_.volumePopoverOpen = false;
                KillTimer(hwnd_, kTimerHideVolPopover);
            }
            renderer_.render(ui_);
            return 0;
        case UiHit::SpeedPopoverBg:
            KillTimer(hwnd_, kTimerHideSpeedPopover);
            return 0;
        case UiHit::SpeedSlider: {
            KillTimer(hwnd_, kTimerHideSpeedPopover);
            ui_.scrubbingSpeed = true;
            SetCapture(hwnd_);
            double sp = renderer_.speedFromX(dipX);
            audio_.setSpeed(sp);
            ui_.speed = audio_.state().speed;
            renderer_.render(ui_);
            return 0;
        }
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
            KillTimer(hwnd_, kTimerHideVolPopover);
            ui_.volumePopoverOpen = !ui_.volumePopoverOpen;
            if (ui_.volumePopoverOpen) {
                ui_.speedPopoverOpen = false;
                KillTimer(hwnd_, kTimerHideSpeedPopover);
            }
            renderer_.render(ui_);
            return 0;
        case UiHit::VolumePopoverBg:
            KillTimer(hwnd_, kTimerHideVolPopover);
            return 0;
        case UiHit::VolumeSlider: {
            KillTimer(hwnd_, kTimerHideVolPopover);
            ui_.scrubbingVolume = true;
            SetCapture(hwnd_);
            double vol = renderer_.volumeRatioFromX(dipX) * 100.0;
            audio_.setVolume(vol);
            ui_.volume = vol;
            ui_.muted = false;
            renderer_.render(ui_);
            return 0;
        }
        case UiHit::DragArea:
            renderer_.render(ui_);
            ReleaseCapture();
            SendMessageW(hwnd_, WM_NCLBUTTONDOWN, HTCAPTION, 0);
            return 0;
        default:
            renderer_.render(ui_);
            return 0;
        }
    }

    case WM_LBUTTONUP: {
        if (ui_.scrubbingSeek || ui_.scrubbingVolume || ui_.scrubbingSpeed) {
            ui_.scrubbingSeek = false;
            ui_.scrubbingVolume = false;
            ui_.scrubbingSpeed = false;
            ReleaseCapture();
            renderer_.render(ui_);
        }
        return 0;
    }

    case WM_KILLFOCUS: {
        if (!ui_.scrubbingVolume && !ui_.scrubbingSpeed && (ui_.volumePopoverOpen || ui_.speedPopoverOpen)) {
            ui_.volumePopoverOpen = false;
            ui_.speedPopoverOpen = false;
            KillTimer(hwnd_, kTimerHideVolPopover);
            KillTimer(hwnd_, kTimerHideSpeedPopover);
            renderer_.render(ui_);
        }
        return 0;
    }

    case WM_MOUSEWHEEL: {
        short delta = GET_WHEEL_DELTA_WPARAM(wParam);
        audio_.adjustVolume(delta > 0 ? 5.0 : -5.0);
        flashVolumePopover();
        syncUiAndRedraw();
        return 0;
    }

    case WM_KEYDOWN: {
        switch (wParam) {
        case VK_ESCAPE:
            if (ui_.volumePopoverOpen || ui_.speedPopoverOpen) {
                ui_.volumePopoverOpen = false;
                ui_.speedPopoverOpen = false;
                renderer_.render(ui_);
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
            flashVolumePopover();
            syncUiAndRedraw();
            return 0;
        case VK_DOWN:
            audio_.adjustVolume(-5.0);
            flashVolumePopover();
            syncUiAndRedraw();
            return 0;
        case VK_OEM_4: // '['
            audio_.adjustSpeed(-0.25);
            flashSpeedPopover();
            syncUiAndRedraw();
            return 0;
        case VK_OEM_6: // ']'
            audio_.adjustSpeed(0.25);
            flashSpeedPopover();
            syncUiAndRedraw();
            return 0;
        case VK_BACK:
            audio_.setSpeed(1.0);
            flashSpeedPopover();
            syncUiAndRedraw();
            return 0;
        case 'M':
            audio_.toggleMute();
            flashVolumePopover();
            syncUiAndRedraw();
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
        KillTimer(hwnd_, kTimerHideVolPopover);
        KillTimer(hwnd_, kTimerHideSpeedPopover);
        smtc_.shutdown();
        audio_.shutdown();
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(hwnd_, msg, wParam, lParam);
}
