#pragma once

#include <windows.h>

#include <string>

#include "audio_engine.h"
#include "metadata.h"
#include "renderer.h"
#include "smtc.h"

enum class ThemeMode {
    System,
    Dark,
    Light,
};

enum class BackdropMode {
    Acrylic,
    Mica,
};

class PopupWindow {
public:
    static constexpr const wchar_t* kWindowClass = L"BoringAudioPlayerWindowClass";
    static constexpr ULONG_PTR kCopyDataOpenFile = 0x42415031; // 'BAP1'

    PopupWindow() = default;
    ~PopupWindow();

    bool create(HINSTANCE hInstance, const std::wstring& initialFilePath);
    int runMessageLoop();

    static bool promptForAudioFile(HWND owner, std::wstring& outPath);

private:
    static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT handleMessage(UINT msg, WPARAM wParam, LPARAM lParam);

    void applyDwmStyling();
    void updateThemeFromRegistry();
    void showContextMenu(int screenX, int screenY);
    void openTrack(const std::wstring& filePath);
    void refreshMetadataDisplay();
    void syncUiAndRedraw();
    void handleMpvEvents();
    void handleSmtcCommand(SmtcCommand cmd);
    void positionOnActiveMonitor();
    void flashVolumePopover();
    void flashSpeedPopover();

    static constexpr UINT WM_APP_MPV_WAKEUP = WM_APP + 1;
    static constexpr UINT WM_APP_SMTC_CMD = WM_APP + 2;
    static constexpr UINT_PTR kTimerHideVolPopover = 101;
    static constexpr UINT_PTR kTimerHideSpeedPopover = 102;

    HWND hwnd_ = nullptr;
    float dpiScale_ = 1.0f;
    bool trackingMouse_ = false;
    bool acrylicActive_ = false;
    bool darkMode_ = true;
    ThemeMode themeMode_ = ThemeMode::System;
    BackdropMode backdropMode_ = BackdropMode::Acrylic;

    AudioEngine audio_;
    Renderer renderer_;
    SmtcController smtc_;
    TrackMetadata metadata_;
    UiModel ui_{};
};
