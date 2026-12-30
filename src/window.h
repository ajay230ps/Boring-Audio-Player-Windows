#pragma once

#include <windows.h>

#include <string>
#include <vector>

#include "audio_engine.h"
#include "metadata.h"
#include "renderer.h"
#include "smtc.h"

enum class ThemeMode {
    System,
    Dark,
    Light,
};

class PopupWindow {
public:
    static constexpr const wchar_t* kWindowClass = L"BoringAudioPlayerWindowClass";
    static constexpr const wchar_t* kPopoverClass = L"BoringAudioPlayerPopoverClass";
    static constexpr ULONG_PTR kCopyDataOpenFile = 0x42415031; // 'BAP1'

    PopupWindow() = default;
    ~PopupWindow();

    bool create(HINSTANCE hInstance, const std::wstring& initialFilePath);
    int runMessageLoop();

    static bool promptForAudioFile(HWND owner, std::wstring& outPath);

private:
    static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK popoverWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

    LRESULT handleMessage(UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT handlePopoverMessage(UINT msg, WPARAM wParam, LPARAM lParam);

    void applyDwmStyling(HWND targetHwnd, bool isMainWindow);
    void updateThemeFromRegistry();
    void showContextMenu(int screenX, int screenY);
    void openTrack(const std::wstring& filePath);
    void handleIncomingFile(const std::wstring& filePath);
    void startQueueTrack(size_t index);
    bool isPlaylistFile(const std::wstring& filePath) const;
    std::vector<std::wstring> parsePlaylist(const std::wstring& playlistPath) const;
    void refreshMetadataDisplay();
    void syncUiAndRedraw();
    void handleMpvEvents();
    void handleSmtcCommand(SmtcCommand cmd);
    void positionOnActiveMonitor();

    void showPopover(PopoverKind kind, bool autoHideFlash);
    void hidePopover();
    void updatePopoverPosition();

    static constexpr UINT WM_APP_MPV_WAKEUP = WM_APP + 1;
    static constexpr UINT WM_APP_SMTC_CMD = WM_APP + 2;
    static constexpr UINT_PTR kTimerHidePopover = 101;

    HWND hwnd_ = nullptr;
    HWND popoverHwnd_ = nullptr;
    float dpiScale_ = 1.0f;
    bool trackingMouse_ = false;
    bool trackingPopoverMouse_ = false;
    bool acrylicActive_ = false;
    bool darkMode_ = true;
    ThemeMode themeMode_ = ThemeMode::System;

    AudioEngine audio_;
    Renderer renderer_;
    SmtcController smtc_;
    TrackMetadata metadata_;
    std::vector<std::wstring> queue_;
    size_t queueIndex_ = 0;
    ULONGLONG lastEnqueueTick_ = 0;
    UiModel ui_{};
};
