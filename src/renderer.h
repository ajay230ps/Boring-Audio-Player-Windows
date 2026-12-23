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
    // Compact 460x252 DIP card:
    // - Album Art (108x108) & Song Tag stack share exact vertical center y=78
    // - Speed (cx=78) & Volume (cx=382) sit in exact middle beneath their horizontal popovers
    static constexpr float kCardWidth = 460.0f;
    static constexpr float kCardHeight = 252.0f;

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

    static double speedToRatio(double speed);
    static std::wstring formatTime(double seconds);
    static std::wstring formatSpeed(double speed);

    // Top-right window controls
    D2D1_RECT_F minBtnRect() const { return D2D1::RectF(400.0f, 10.0f, 424.0f, 34.0f); }
    D2D1_RECT_F closeBtnRect() const { return D2D1::RectF(428.0f, 10.0f, 452.0f, 34.0f); }

    // Header: Album art (y=24..132, center y=78) + Song Tag stack (y=39..117, center y=78)
    D2D1_RECT_F artRect() const { return D2D1::RectF(24.0f, 24.0f, 132.0f, 132.0f); }

    // Full-width seekbar + stacked start/end timestamps
    D2D1_RECT_F seekTrackRect() const { return D2D1::RectF(24.0f, 152.0f, 436.0f, 156.0f); }
    D2D1_RECT_F seekHitRect() const { return D2D1::RectF(20.0f, 142.0f, 440.0f, 166.0f); }

    // Symmetrical bottom row (row_cy = 212)
    // Speed button center = 78.0, Volume button center = 382.0 (exact mirror around cx = 230.0)
    D2D1_RECT_F speedBtnRect() const { return D2D1::RectF(44.0f, 197.0f, 112.0f, 227.0f); }
    D2D1_RECT_F back10BtnRect() const { return D2D1::RectF(156.0f, 196.0f, 188.0f, 228.0f); }
    D2D1_RECT_F playBtnRect() const { return D2D1::RectF(202.0f, 192.0f, 258.0f, 232.0f); }
    D2D1_RECT_F fwd10BtnRect() const { return D2D1::RectF(272.0f, 196.0f, 304.0f, 228.0f); }
    D2D1_RECT_F volBtnRect() const { return D2D1::RectF(365.0f, 195.0f, 399.0f, 229.0f); }

    // Horizontal popovers centered DIRECTLY over their respective icons:
    // Speed popover: x = 12..144 (width 132, exact center = 78.0 == SpeedBtn center!)
    D2D1_RECT_F speedPopoverRect() const { return D2D1::RectF(12.0f, 155.0f, 144.0f, 189.0f); }
    D2D1_RECT_F speedSliderTrack() const { return D2D1::RectF(24.0f, 170.0f, 102.0f, 174.0f); }
    D2D1_RECT_F speedSliderHit() const { return D2D1::RectF(18.0f, 157.0f, 108.0f, 187.0f); }

    // Volume popover: x = 316..448 (width 132, exact center = 382.0 == VolumeBtn center!)
    D2D1_RECT_F volPopoverRect() const { return D2D1::RectF(316.0f, 155.0f, 448.0f, 189.0f); }
    D2D1_RECT_F volSliderTrack() const { return D2D1::RectF(328.0f, 170.0f, 406.0f, 174.0f); }
    D2D1_RECT_F volSliderHit() const { return D2D1::RectF(322.0f, 157.0f, 412.0f, 187.0f); }

    HWND hwnd_ = nullptr;
    float dpiScale_ = 1.0f;
    UINT pixelWidth_ = 460;
    UINT pixelHeight_ = 252;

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
    Microsoft::WRL::ComPtr<IDWriteTextFormat> smallValFmt_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> tenFmt_;

    Microsoft::WRL::ComPtr<IWICImagingFactory> wicFactory_;
    Microsoft::WRL::ComPtr<ID2D1Bitmap> albumArtBitmap_;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush_;
};
