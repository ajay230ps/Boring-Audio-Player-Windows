#pragma once

#include <windows.h>
#include <d2d1_1.h>
#include <d3d11.h>
#include <dcomp.h>
#include <dwrite_3.h>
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
    SeekBack10Btn,
    PlayPauseBtn,
    SeekFwd10Btn,
    VolumeBtn,
};

enum class PopoverKind {
    None,
    Speed,
    Volume,
};

struct UiModel {
    std::wstring title;
    std::wstring subtitle;     // "Artist · Album" single line (v3 layout)
    std::wstring techInfoLine; // "FLAC · 24-bit · 48 kHz · 1411 kbps"
    double position = 0.0;
    double duration = 0.0;
    double volume = 100.0;
    double speed = 1.0;
    bool paused = false;
    bool muted = false;
    bool darkMode = true;
    bool acrylicActive = true;
    PopoverKind activePopover = PopoverKind::None;
    UiHit hovered = UiHit::None;
    bool popoverSliderHovered = false;
    bool scrubbingSeek = false;
    bool scrubbingVolume = false;
    bool scrubbingSpeed = false;
};

class Renderer {
public:
    // Compact v3-based 384x200 DIP card + unconstrained 156x34 floating popover window
    static constexpr float kCardWidth = 384.0f;
    static constexpr float kCardHeight = 200.0f;
    static constexpr float kPopoverWidth = 156.0f;
    static constexpr float kPopoverHeight = 34.0f;

    static constexpr float kSpeedCenterX = 49.0f;   // Flush-left speed pill center (x=16..82)
    static constexpr float kVolumeCenterX = 353.0f; // Flush-right volume icon center (x=338..368)
    static constexpr float kPopoverBottomY = 146.0f;

    Renderer() = default;
    ~Renderer();

    bool initialize(HWND mainHwnd, HWND popoverHwnd, float dpiScale);
    void resize(UINT mainPixelW, UINT mainPixelH, UINT popPixelW, UINT popPixelH, float dpiScale);
    void setAlbumArt(const std::vector<uint8_t>& imageBytes);
    void clearAlbumArt();

    void render(const UiModel& model);
    void renderPopover(const UiModel& model);

    UiHit hitTest(float dipX, float dipY) const;
    bool hitTestPopoverSlider(float dipX, float dipY) const;
    double seekRatioFromX(float dipX) const;
    double popoverVolumeRatioFromX(float dipX) const;
    double popoverSpeedFromX(float dipX) const;

private:
    bool createDeviceResources();
    bool createMainSwapChainTarget(UINT pixelWidth, UINT pixelHeight);
    bool createPopoverSwapChainTarget(UINT pixelWidth, UINT pixelHeight);

    void loadCustomFonts();
    bool loadEmbeddedVariableFont(
        UINT resourceId,
        const wchar_t* preferredFamily,
        Microsoft::WRL::ComPtr<IDWriteFontCollection1>& outCollection,
        std::wstring& outFamily);
    void createTextFormats();

    static std::wstring selectFamilyName(IDWriteFontCollection1* collection, const wchar_t* preferredFamily);
    std::wstring resolveSystemFont(const std::vector<const wchar_t*>& candidates, const wchar_t* fallback) const;

    void drawSeek10Icon(float cx, float cy, bool forward, D2D1_COLOR_F color);
    void drawGaugeIcon(float cx, float cy, D2D1_COLOR_F color);
    void drawSpeakerIcon(float cx, float cy, double volume, bool muted, D2D1_COLOR_F color);

    static double speedToRatio(double speed);
    static std::wstring formatTime(double seconds);
    static std::wstring formatSpeed(double speed);

    // Top-right minimal window controls
    D2D1_RECT_F minBtnRect() const { return D2D1::RectF(336.0f, 8.0f, 356.0f, 28.0f); }
    D2D1_RECT_F closeBtnRect() const { return D2D1::RectF(358.0f, 8.0f, 378.0f, 28.0f); }

    // v3 Header: Left 84x84 Album Art (y=16..100, center=58.0) & middle-aligned right details
    D2D1_RECT_F artRect() const { return D2D1::RectF(16.0f, 16.0f, 100.0f, 100.0f); }

    // Full-width seekbar + stacked start/end timestamps
    D2D1_RECT_F seekTrackRect() const { return D2D1::RectF(16.0f, 116.0f, 368.0f, 120.0f); }
    D2D1_RECT_F seekHitRect() const { return D2D1::RectF(12.0f, 108.0f, 372.0f, 128.0f); }

    // Symmetrical bottom control row (row_cy = 168.0, card center cx = 192.0)
    D2D1_RECT_F speedBtnRect() const { return D2D1::RectF(16.0f, 154.0f, 82.0f, 182.0f); }
    D2D1_RECT_F back10BtnRect() const { return D2D1::RectF(124.0f, 154.0f, 152.0f, 182.0f); }
    D2D1_RECT_F playBtnRect() const { return D2D1::RectF(166.0f, 151.0f, 218.0f, 185.0f); }
    D2D1_RECT_F fwd10BtnRect() const { return D2D1::RectF(232.0f, 154.0f, 260.0f, 182.0f); }
    D2D1_RECT_F volBtnRect() const { return D2D1::RectF(338.0f, 153.0f, 368.0f, 183.0f); }

    // Local coordinates inside the separate 156x34 floating popover window
    D2D1_RECT_F popSliderTrack() const { return D2D1::RectF(14.0f, 15.0f, 104.0f, 19.0f); }
    D2D1_RECT_F popSliderHit() const { return D2D1::RectF(6.0f, 2.0f, 110.0f, 32.0f); }

    HWND mainHwnd_ = nullptr;
    HWND popoverHwnd_ = nullptr;
    float dpiScale_ = 1.0f;
    UINT mainPixelW_ = 384;
    UINT mainPixelH_ = 200;
    UINT popPixelW_ = 156;
    UINT popPixelH_ = 34;

    Microsoft::WRL::ComPtr<ID3D11Device> d3dDevice_;
    Microsoft::WRL::ComPtr<IDXGIDevice> dxgiDevice_;
    Microsoft::WRL::ComPtr<IDCompositionDevice> dcompDevice_;

    Microsoft::WRL::ComPtr<IDXGISwapChain1> swapChain_;
    Microsoft::WRL::ComPtr<IDCompositionTarget> dcompTarget_;
    Microsoft::WRL::ComPtr<IDCompositionVisual> dcompVisual_;
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> targetBitmap_;

    Microsoft::WRL::ComPtr<IDXGISwapChain1> popSwapChain_;
    Microsoft::WRL::ComPtr<IDCompositionTarget> popDcompTarget_;
    Microsoft::WRL::ComPtr<IDCompositionVisual> popDcompVisual_;
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> popTargetBitmap_;

    Microsoft::WRL::ComPtr<ID2D1Factory1> d2dFactory_;
    Microsoft::WRL::ComPtr<ID2D1Device> d2dDevice_;
    Microsoft::WRL::ComPtr<ID2D1DeviceContext> d2dContext_;

    Microsoft::WRL::ComPtr<IDWriteFactory> dwriteFactory_;
    Microsoft::WRL::ComPtr<IDWriteFactory5> dwriteFactory5_;
    Microsoft::WRL::ComPtr<IDWriteInMemoryFontFileLoader> inMemoryFontLoader_;

    // Embedded SIL OFL variable font collections:
    // Google Sans Flex (Song Name, Artist, Album) + Roboto Mono (all UI chrome)
    Microsoft::WRL::ComPtr<IDWriteFontCollection1> sansFontCollection_;
    std::wstring sansFontFamily_;
    Microsoft::WRL::ComPtr<IDWriteFontCollection1> monoFontCollection_;
    std::wstring monoFontFamily_;

    Microsoft::WRL::ComPtr<IDWriteTextFormat> titleFmt_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> subFmt_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> techFmt_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> timeLeftFmt_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> timeRightFmt_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> pillFmt_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> popValFmt_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> tenFmt_;

    Microsoft::WRL::ComPtr<IWICImagingFactory> wicFactory_;
    Microsoft::WRL::ComPtr<ID2D1Bitmap> albumArtBitmap_;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush_;
};
