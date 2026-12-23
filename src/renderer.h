#pragma once

#include <windows.h>
#include <d2d1_1.h>
#include <d3d11.h>
#include <dcomp.h>
#include <dwrite.h>
#include <dxgi1_2.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <cstdint>
#include <string>
#include <vector>

enum class UiHit {
    None,
    DragArea,
    MinimizeBtn,
    CloseBtn,
    SeekBar,
    SpeedBtn,
    SpeedPopoverBg,
    SpeedSlider,
    SeekBack10Btn,
    PlayPauseBtn,
    SeekFwd10Btn,
    VolumeBtn,
    VolumePopoverBg,
    VolumeSlider,
};

struct UiModel {
    std::wstring title;
    std::wstring subtitle;     // "Artist · Album" single line
    std::wstring techInfoLine; // "FLAC · 24-bit · 48 kHz · 1411 kbps"
    double position = 0.0;
    double duration = 0.0;
    double volume = 100.0;
    double speed = 1.0;
    bool paused = false;
    bool muted = false;
    bool darkMode = true;
    bool acrylicActive = true;
    bool speedPopoverOpen = false;
    bool volumePopoverOpen = false;
    UiHit hovered = UiHit::None;
    bool scrubbingSeek = false;
    bool scrubbingVolume = false;
    bool scrubbingSpeed = false;
};

class Renderer {
public:
    static constexpr float kCardWidth = 400.0f;
    static constexpr float kCardHeight = 412.0f;

    Renderer() = default;
    ~Renderer() = default;

    bool initialize(HWND hwnd, float dpiScale);
    void resize(UINT pixelWidth, UINT pixelHeight, float dpiScale);
    void setAlbumArt(const std::vector<uint8_t>& imageBytes);
    void clearAlbumArt();

    void render(const UiModel& model);

    UiHit hitTest(float dipX, float dipY, bool speedPopoverOpen, bool volumePopoverOpen) const;
    double seekRatioFromX(float dipX) const;
    double volumeRatioFromX(float dipX) const;
    double speedFromX(float dipX) const;

private:
    bool createDeviceResources();
    bool createSwapChainTarget(UINT pixelWidth, UINT pixelHeight);
    void createTextFormats();
    std::wstring resolveFontFamily(const wchar_t* preferred, const wchar_t* fallback) const;

    void drawSeek10Icon(float cx, float cy, bool forward, D2D1_COLOR_F color);
    void drawGaugeIcon(float cx, float cy, D2D1_COLOR_F color);
    void drawSpeakerIcon(float cx, float cy, double volume, bool muted, D2D1_COLOR_F color);

    static std::wstring formatTime(double seconds);
    static std::wstring formatSpeed(double speed);

    // Exact 400x412 Decibels-inspired symmetrical DIP coordinates
    D2D1_RECT_F minBtnRect() const { return D2D1::RectF(340.0f, 12.0f, 364.0f, 36.0f); }
    D2D1_RECT_F closeBtnRect() const { return D2D1::RectF(368.0f, 12.0f, 392.0f, 36.0f); }
    D2D1_RECT_F artRect() const { return D2D1::RectF(114.0f, 74.0f, 286.0f, 246.0f); }

    D2D1_RECT_F seekTrackRect() const { return D2D1::RectF(24.0f, 298.0f, 376.0f, 302.0f); }
    D2D1_RECT_F seekHitRect() const { return D2D1::RectF(20.0f, 288.0f, 380.0f, 312.0f); }

    // Symmetrical bottom row (row_cy = 368)
    D2D1_RECT_F speedBtnRect() const { return D2D1::RectF(24.0f, 353.0f, 92.0f, 383.0f); }
    D2D1_RECT_F back10BtnRect() const { return D2D1::RectF(124.0f, 352.0f, 156.0f, 384.0f); }
    D2D1_RECT_F playBtnRect() const { return D2D1::RectF(172.0f, 348.0f, 228.0f, 388.0f); }
    D2D1_RECT_F fwd10BtnRect() const { return D2D1::RectF(244.0f, 352.0f, 276.0f, 384.0f); }
    D2D1_RECT_F volBtnRect() const { return D2D1::RectF(344.0f, 352.0f, 376.0f, 384.0f); }

    // Hidden click-to-reveal popovers (appear cleanly above Speed / Volume icons)
    D2D1_RECT_F speedPopoverRect() const { return D2D1::RectF(24.0f, 306.0f, 200.0f, 344.0f); }
    D2D1_RECT_F speedSliderTrack() const { return D2D1::RectF(38.0f, 323.0f, 148.0f, 327.0f); }
    D2D1_RECT_F speedSliderHit() const { return D2D1::RectF(32.0f, 310.0f, 154.0f, 340.0f); }

    D2D1_RECT_F volPopoverRect() const { return D2D1::RectF(204.0f, 306.0f, 376.0f, 344.0f); }
    D2D1_RECT_F volSliderTrack() const { return D2D1::RectF(218.0f, 323.0f, 328.0f, 327.0f); }
    D2D1_RECT_F volSliderHit() const { return D2D1::RectF(212.0f, 310.0f, 334.0f, 340.0f); }

    HWND hwnd_ = nullptr;
    float dpiScale_ = 1.0f;
    UINT pixelWidth_ = 400;
    UINT pixelHeight_ = 412;

    Microsoft::WRL::ComPtr<ID3D11Device> d3dDevice_;
    Microsoft::WRL::ComPtr<IDXGIDevice> dxgiDevice_;
    Microsoft::WRL::ComPtr<IDXGISwapChain1> swapChain_;
    Microsoft::WRL::ComPtr<IDCompositionDevice> dcompDevice_;
    Microsoft::WRL::ComPtr<IDCompositionTarget> dcompTarget_;
    Microsoft::WRL::ComPtr<IDCompositionVisual> dcompVisual_;

    Microsoft::WRL::ComPtr<ID2D1Factory1> d2dFactory_;
    Microsoft::WRL::ComPtr<ID2D1Device> d2dDevice_;
    Microsoft::WRL::ComPtr<ID2D1DeviceContext> d2dContext_;
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> targetBitmap_;

    Microsoft::WRL::ComPtr<IDWriteFactory> dwriteFactory_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> titleFmt_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> subFmt_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> techFmt_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> timeLeftFmt_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> timeRightFmt_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> pillFmt_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> tenFmt_;

    Microsoft::WRL::ComPtr<IWICImagingFactory> wicFactory_;
    Microsoft::WRL::ComPtr<ID2D1Bitmap> albumArtBitmap_;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush_;
};
