#include "renderer.h"

#include <shlwapi.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

using Microsoft::WRL::ComPtr;

namespace {
constexpr float kPi = 3.14159265358979323846f;

bool ptInRect(float x, float y, const D2D1_RECT_F& r) {
    return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
}

D2D1_COLOR_F rgba(uint8_t r, uint8_t g, uint8_t b, float a = 1.0f) {
    return D2D1::ColorF(r / 255.0f, g / 255.0f, b / 255.0f, a);
}
} // namespace

bool Renderer::initialize(HWND hwnd, float dpiScale) {
    hwnd_ = hwnd;
    dpiScale_ = dpiScale;
    pixelWidth_ = static_cast<UINT>(std::lround(kCardWidth * dpiScale));
    pixelHeight_ = static_cast<UINT>(std::lround(kCardHeight * dpiScale));

    if (!createDeviceResources()) {
        return false;
    }
    if (!createSwapChainTarget(pixelWidth_, pixelHeight_)) {
        return false;
    }
    createTextFormats();
    return true;
}

bool Renderer::createDeviceResources() {
    D2D1_FACTORY_OPTIONS opts{};
    if (FAILED(D2D1CreateFactory(
            D2D1_FACTORY_TYPE_SINGLE_THREADED,
            __uuidof(ID2D1Factory1),
            &opts,
            reinterpret_cast<void**>(d2dFactory_.GetAddressOf())))) {
        return false;
    }

    if (FAILED(DWriteCreateFactory(
            DWRITE_FACTORY_TYPE_SHARED,
            __uuidof(IDWriteFactory),
            reinterpret_cast<IUnknown**>(dwriteFactory_.GetAddressOf())))) {
        return false;
    }

    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wicFactory_)))) {
        return false;
    }

    UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1 };
    HRESULT hr = D3D11CreateDevice(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags,
        levels, _countof(levels), D3D11_SDK_VERSION,
        &d3dDevice_, nullptr, nullptr);
    if (FAILED(hr)) {
        hr = D3D11CreateDevice(
            nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags,
            levels, _countof(levels), D3D11_SDK_VERSION,
            &d3dDevice_, nullptr, nullptr);
        if (FAILED(hr)) return false;
    }

    if (FAILED(d3dDevice_.As(&dxgiDevice_))) return false;
    if (FAILED(d2dFactory_->CreateDevice(dxgiDevice_.Get(), &d2dDevice_))) return false;
    if (FAILED(d2dDevice_->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &d2dContext_))) return false;
    if (FAILED(d2dContext_->CreateSolidColorBrush(D2D1::ColorF(D2D1::ColorF::White), &brush_))) return false;

    ComPtr<IDXGIAdapter> adapter;
    if (FAILED(dxgiDevice_->GetAdapter(&adapter))) return false;
    ComPtr<IDXGIFactory2> dxgiFactory;
    if (FAILED(adapter->GetParent(IID_PPV_ARGS(&dxgiFactory)))) return false;

    DXGI_SWAP_CHAIN_DESC1 scDesc{};
    scDesc.Width = std::max(1u, pixelWidth_);
    scDesc.Height = std::max(1u, pixelHeight_);
    scDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    scDesc.SampleDesc.Count = 1;
    scDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scDesc.BufferCount = 2;
    scDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    scDesc.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;

    if (FAILED(dxgiFactory->CreateSwapChainForComposition(dxgiDevice_.Get(), &scDesc, nullptr, &swapChain_))) {
        return false;
    }

    if (FAILED(DCompositionCreateDevice(dxgiDevice_.Get(), IID_PPV_ARGS(&dcompDevice_)))) return false;
    if (FAILED(dcompDevice_->CreateTargetForHwnd(hwnd_, TRUE, &dcompTarget_))) return false;
    if (FAILED(dcompDevice_->CreateVisual(&dcompVisual_))) return false;
    if (FAILED(dcompVisual_->SetContent(swapChain_.Get()))) return false;
    if (FAILED(dcompTarget_->SetRoot(dcompVisual_.Get()))) return false;
    if (FAILED(dcompDevice_->Commit())) return false;

    return true;
}

bool Renderer::createSwapChainTarget(UINT pixelWidth, UINT pixelHeight) {
    if (!d2dContext_ || !swapChain_) return false;

    d2dContext_->SetTarget(nullptr);
    targetBitmap_.Reset();

    HRESULT hr = swapChain_->ResizeBuffers(
        2, std::max(1u, pixelWidth), std::max(1u, pixelHeight),
        DXGI_FORMAT_B8G8R8A8_UNORM, 0);
    if (FAILED(hr)) return false;

    ComPtr<IDXGISurface> surface;
    if (FAILED(swapChain_->GetBuffer(0, IID_PPV_ARGS(&surface)))) return false;

    D2D1_BITMAP_PROPERTIES1 props = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
        96.0f * dpiScale_,
        96.0f * dpiScale_);

    if (FAILED(d2dContext_->CreateBitmapFromDxgiSurface(surface.Get(), &props, &targetBitmap_))) {
        return false;
    }

    d2dContext_->SetDpi(96.0f * dpiScale_, 96.0f * dpiScale_);
    d2dContext_->SetTarget(targetBitmap_.Get());
    d2dContext_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    return true;
}

std::wstring Renderer::resolveFontFamily(const wchar_t* preferred, const wchar_t* fallback) const {
    if (!dwriteFactory_) return fallback;
    ComPtr<IDWriteFontCollection> collection;
    if (SUCCEEDED(dwriteFactory_->GetSystemFontCollection(&collection)) && collection) {
        UINT32 index = 0;
        BOOL exists = FALSE;
        if (SUCCEEDED(collection->FindFamilyName(preferred, &index, &exists)) && exists) {
            return preferred;
        }
    }
    return fallback;
}

void Renderer::createTextFormats() {
    std::wstring displayFont = resolveFontFamily(L"Segoe UI Variable Display", L"Segoe UI");
    std::wstring bodyFont = resolveFontFamily(L"Segoe UI Variable Text", L"Segoe UI");

    auto makeFmt = [&](const std::wstring& family, DWRITE_FONT_WEIGHT weight, float size,
                       DWRITE_TEXT_ALIGNMENT align, DWRITE_PARAGRAPH_ALIGNMENT valign,
                       bool addEllipsis, ComPtr<IDWriteTextFormat>& out) {
        dwriteFactory_->CreateTextFormat(
            family.c_str(), nullptr, weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
            size, L"en-us", &out);
        if (out) {
            out->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            out->SetTextAlignment(align);
            out->SetParagraphAlignment(valign);
            if (addEllipsis) {
                DWRITE_TRIMMING trim{ DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
                ComPtr<IDWriteInlineObject> ellipsis;
                dwriteFactory_->CreateEllipsisTrimmingSign(out.Get(), &ellipsis);
                out->SetTrimming(&trim, ellipsis.Get());
            }
        }
    };

    makeFmt(displayFont, DWRITE_FONT_WEIGHT_SEMI_BOLD, 16.0f, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true, titleFmt_);
    makeFmt(bodyFont, DWRITE_FONT_WEIGHT_REGULAR, 12.2f, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true, subFmt_);
    makeFmt(bodyFont, DWRITE_FONT_WEIGHT_SEMI_BOLD, 10.0f, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true, techFmt_);
    makeFmt(bodyFont, DWRITE_FONT_WEIGHT_REGULAR, 10.2f, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_NEAR, false, timeLeftFmt_);
    makeFmt(bodyFont, DWRITE_FONT_WEIGHT_REGULAR, 10.2f, DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_PARAGRAPH_ALIGNMENT_NEAR, false, timeRightFmt_);
    makeFmt(bodyFont, DWRITE_FONT_WEIGHT_SEMI_BOLD, 10.4f, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, false, pillFmt_);
    makeFmt(bodyFont, DWRITE_FONT_WEIGHT_SEMI_BOLD, 9.6f, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, false, smallValFmt_);
    makeFmt(bodyFont, DWRITE_FONT_WEIGHT_BOLD, 7.6f, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, false, tenFmt_);
}

void Renderer::resize(UINT pixelWidth, UINT pixelHeight, float dpiScale) {
    pixelWidth_ = pixelWidth;
    pixelHeight_ = pixelHeight;
    dpiScale_ = dpiScale;
    createSwapChainTarget(pixelWidth, pixelHeight);
}

void Renderer::clearAlbumArt() {
    albumArtBitmap_.Reset();
}

void Renderer::setAlbumArt(const std::vector<uint8_t>& imageBytes) {
    albumArtBitmap_.Reset();
    if (imageBytes.empty() || !wicFactory_ || !d2dContext_) return;

    IStream* rawStream = SHCreateMemStream(imageBytes.data(), static_cast<UINT>(imageBytes.size()));
    if (!rawStream) return;
    ComPtr<IStream> stream;
    stream.Attach(rawStream);

    ComPtr<IWICBitmapDecoder> decoder;
    if (FAILED(wicFactory_->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnLoad, &decoder))) {
        return;
    }

    ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(decoder->GetFrame(0, &frame))) return;

    ComPtr<IWICBitmapScaler> scaler;
    if (FAILED(wicFactory_->CreateBitmapScaler(&scaler))) return;

    UINT w = 0, h = 0;
    frame->GetSize(&w, &h);
    UINT targetW = 256, targetH = 256;
    if (w > 0 && h > 0) {
        if (w >= h) {
            targetW = 256;
            targetH = std::max(1u, static_cast<UINT>(256.0 * h / w));
        } else {
            targetH = 256;
            targetW = std::max(1u, static_cast<UINT>(256.0 * w / h));
        }
    }
    if (FAILED(scaler->Initialize(frame.Get(), targetW, targetH, WICBitmapInterpolationModeHighQualityCubic))) {
        return;
    }

    ComPtr<IWICFormatConverter> converter;
    if (FAILED(wicFactory_->CreateFormatConverter(&converter))) return;
    if (FAILED(converter->Initialize(
            scaler.Get(),
            GUID_WICPixelFormat32bppPBGRA,
            WICBitmapDitherTypeNone,
            nullptr,
            0.0,
            WICBitmapPaletteTypeMedianCut))) {
        return;
    }

    d2dContext_->CreateBitmapFromWicBitmap(converter.Get(), nullptr, &albumArtBitmap_);
}

std::wstring Renderer::formatTime(double seconds) {
    if (seconds < 0.0 || !std::isfinite(seconds)) seconds = 0.0;
    int total = static_cast<int>(std::floor(seconds));
    int hrs = total / 3600;
    int mins = (total % 3600) / 60;
    int secs = total % 60;
    wchar_t buf[32];
    if (hrs > 0) {
        std::swprintf(buf, _countof(buf), L"%d:%02d:%02d", hrs, mins, secs);
    } else {
        std::swprintf(buf, _countof(buf), L"%02d:%02d", mins, secs);
    }
    return buf;
}

std::wstring Renderer::formatSpeed(double speed) {
    double snapped = std::round(speed * 100.0) / 100.0;
    int hundredths = static_cast<int>(std::lround(snapped * 100.0));
    wchar_t buf[24];
    if (hundredths % 10 == 0) {
        std::swprintf(buf, _countof(buf), L"%.1f\u00D7", snapped);
    } else {
        std::swprintf(buf, _countof(buf), L"%.2f\u00D7", snapped);
    }
    return buf;
}

// Two-half scale so 1.0x sits at the EXACT 50% midpoint of the speed slider (0.25x..1.0x | 1.0x..2.0x)
double Renderer::speedToRatio(double speed) {
    double s = std::clamp(speed, 0.25, 2.00);
    if (s <= 1.0) {
        return ((s - 0.25) / 0.75) * 0.5;
    }
    return 0.5 + ((s - 1.0) / 1.0) * 0.5;
}

double Renderer::speedFromX(float dipX) const {
    auto r = speedSliderTrack();
    double ratio = std::clamp(static_cast<double>(dipX - r.left) / static_cast<double>(r.right - r.left), 0.0, 1.0);
    if (ratio <= 0.5) {
        return 0.25 + (ratio / 0.5) * 0.75;
    }
    return 1.0 + ((ratio - 0.5) / 0.5) * 1.0;
}

UiHit Renderer::hitTest(float dipX, float dipY, bool speedPopoverOpen, bool volumePopoverOpen) const {
    if (speedPopoverOpen && ptInRect(dipX, dipY, speedPopoverRect())) {
        if (ptInRect(dipX, dipY, speedSliderHit())) return UiHit::SpeedSlider;
        return UiHit::SpeedPopoverBg;
    }
    if (volumePopoverOpen && ptInRect(dipX, dipY, volPopoverRect())) {
        if (ptInRect(dipX, dipY, volSliderHit())) return UiHit::VolumeSlider;
        return UiHit::VolumePopoverBg;
    }

    if (ptInRect(dipX, dipY, closeBtnRect())) return UiHit::CloseBtn;
    if (ptInRect(dipX, dipY, minBtnRect())) return UiHit::MinimizeBtn;
    if (ptInRect(dipX, dipY, seekHitRect())) return UiHit::SeekBar;
    if (ptInRect(dipX, dipY, speedBtnRect())) return UiHit::SpeedBtn;
    if (ptInRect(dipX, dipY, back10BtnRect())) return UiHit::SeekBack10Btn;
    if (ptInRect(dipX, dipY, playBtnRect())) return UiHit::PlayPauseBtn;
    if (ptInRect(dipX, dipY, fwd10BtnRect())) return UiHit::SeekFwd10Btn;
    if (ptInRect(dipX, dipY, volBtnRect())) return UiHit::VolumeBtn;
    if (dipX >= 0 && dipX <= kCardWidth && dipY >= 0 && dipY <= kCardHeight) return UiHit::DragArea;
    return UiHit::None;
}

double Renderer::seekRatioFromX(float dipX) const {
    auto r = seekTrackRect();
    return std::clamp(static_cast<double>(dipX - r.left) / static_cast<double>(r.right - r.left), 0.0, 1.0);
}

double Renderer::volumeRatioFromX(float dipX) const {
    auto r = volSliderTrack();
    return std::clamp(static_cast<double>(dipX - r.left) / static_cast<double>(r.right - r.left), 0.0, 1.0);
}

void Renderer::drawSeek10Icon(float cx, float cy, bool forward, D2D1_COLOR_F color) {
    brush_->SetColor(color);
    const float rad = 9.0f;

    // Exact mirror-symmetric 315-degree large arcs strictly centered at (cx, cy):
    // +10s: -45 deg (1:30) clockwise -> -90 deg (12:00) [315 deg sweep]
    // -10s: -135 deg (10:30) counter-clockwise -> -90 deg (12:00) [315 deg sweep]
    ComPtr<ID2D1PathGeometry> arcGeo;
    if (SUCCEEDED(d2dFactory_->CreatePathGeometry(&arcGeo))) {
        ComPtr<ID2D1GeometrySink> sink;
        if (SUCCEEDED(arcGeo->Open(&sink))) {
            float startDeg = forward ? -45.0f : -135.0f;
            float endDeg = -90.0f;
            float sRad = startDeg * kPi / 180.0f;
            float eRad = endDeg * kPi / 180.0f;

            D2D1_POINT_2F startPt = D2D1::Point2F(cx + rad * std::cos(sRad), cy + rad * std::sin(sRad));
            D2D1_POINT_2F endPt = D2D1::Point2F(cx + rad * std::cos(eRad), cy + rad * std::sin(eRad));

            sink->BeginFigure(startPt, D2D1_FIGURE_BEGIN_HOLLOW);
            D2D1_ARC_SEGMENT arc{};
            arc.point = endPt;
            arc.size = D2D1::SizeF(rad, rad);
            arc.rotationAngle = 0.0f;
            arc.sweepDirection = forward ? D2D1_SWEEP_DIRECTION_CLOCKWISE : D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE;
            arc.arcSize = D2D1_ARC_SIZE_LARGE;
            sink->AddArc(arc);
            sink->EndFigure(D2D1_FIGURE_END_OPEN);
            sink->Close();
            d2dContext_->DrawGeometry(arcGeo.Get(), brush_.Get(), 1.45f);
        }
    }

    // Crisp horizontal arrowhead right at 12 o'clock pointing into the gap
    ComPtr<ID2D1PathGeometry> headGeo;
    if (SUCCEEDED(d2dFactory_->CreatePathGeometry(&headGeo))) {
        ComPtr<ID2D1GeometrySink> sink;
        if (SUCCEEDED(headGeo->Open(&sink))) {
            float dir = forward ? 1.0f : -1.0f;
            float ax = cx;
            float ay = cy - rad;
            sink->BeginFigure(D2D1::Point2F(ax + dir * 4.0f, ay), D2D1_FIGURE_BEGIN_FILLED);
            sink->AddLine(D2D1::Point2F(ax - dir * 1.2f, ay - 3.0f));
            sink->AddLine(D2D1::Point2F(ax - dir * 1.2f, ay + 3.0f));
            sink->EndFigure(D2D1_FIGURE_END_CLOSED);
            sink->Close();
            d2dContext_->FillGeometry(headGeo.Get(), brush_.Get());
        }
    }

    if (tenFmt_) {
        d2dContext_->DrawText(
            L"10", 2, tenFmt_.Get(),
            D2D1::RectF(cx - 9.0f, cy - 7.5f, cx + 9.0f, cy + 8.5f),
            brush_.Get());
    }
}

void Renderer::drawGaugeIcon(float cx, float cy, D2D1_COLOR_F color) {
    brush_->SetColor(color);
    const float rad = 6.2f;

    ComPtr<ID2D1PathGeometry> arcGeo;
    if (SUCCEEDED(d2dFactory_->CreatePathGeometry(&arcGeo))) {
        ComPtr<ID2D1GeometrySink> sink;
        if (SUCCEEDED(arcGeo->Open(&sink))) {
            float sRad = 155.0f * kPi / 180.0f;
            float eRad = 25.0f * kPi / 180.0f;
            D2D1_POINT_2F startPt = D2D1::Point2F(cx + rad * std::cos(sRad), cy + 1.0f + rad * std::sin(sRad));
            D2D1_POINT_2F endPt = D2D1::Point2F(cx + rad * std::cos(eRad), cy + 1.0f + rad * std::sin(eRad));

            sink->BeginFigure(startPt, D2D1_FIGURE_BEGIN_HOLLOW);
            D2D1_ARC_SEGMENT arc{};
            arc.point = endPt;
            arc.size = D2D1::SizeF(rad, rad);
            arc.sweepDirection = D2D1_SWEEP_DIRECTION_CLOCKWISE;
            arc.arcSize = D2D1_ARC_SIZE_LARGE;
            sink->AddArc(arc);
            sink->EndFigure(D2D1_FIGURE_END_OPEN);
            sink->Close();
            d2dContext_->DrawGeometry(arcGeo.Get(), brush_.Get(), 1.35f);
        }
    }

    d2dContext_->DrawLine(
        D2D1::Point2F(cx, cy + 1.8f),
        D2D1::Point2F(cx + 3.2f, cy - 2.4f),
        brush_.Get(), 1.35f);
    d2dContext_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy + 1.8f), 1.3f, 1.3f), brush_.Get());
}

void Renderer::drawSpeakerIcon(float cx, float cy, double volume, bool muted, D2D1_COLOR_F color) {
    brush_->SetColor(color);

    ComPtr<ID2D1PathGeometry> spk;
    if (SUCCEEDED(d2dFactory_->CreatePathGeometry(&spk))) {
        ComPtr<ID2D1GeometrySink> sink;
        if (SUCCEEDED(spk->Open(&sink))) {
            sink->BeginFigure(D2D1::Point2F(cx - 6.0f, cy - 2.3f), D2D1_FIGURE_BEGIN_FILLED);
            sink->AddLine(D2D1::Point2F(cx - 3.0f, cy - 2.3f));
            sink->AddLine(D2D1::Point2F(cx + 0.8f, cy - 5.6f));
            sink->AddLine(D2D1::Point2F(cx + 0.8f, cy + 5.6f));
            sink->AddLine(D2D1::Point2F(cx - 3.0f, cy + 2.3f));
            sink->AddLine(D2D1::Point2F(cx - 6.0f, cy + 2.3f));
            sink->EndFigure(D2D1_FIGURE_END_CLOSED);
            sink->Close();
            d2dContext_->FillGeometry(spk.Get(), brush_.Get());
        }
    }

    if (muted || volume <= 0.5) {
        d2dContext_->DrawLine(D2D1::Point2F(cx + 2.8f, cy - 2.6f), D2D1::Point2F(cx + 7.2f, cy + 2.6f), brush_.Get(), 1.4f);
        d2dContext_->DrawLine(D2D1::Point2F(cx + 7.2f, cy - 2.6f), D2D1::Point2F(cx + 2.8f, cy + 2.6f), brush_.Get(), 1.4f);
    } else {
        auto drawWave = [&](float r) {
            ComPtr<ID2D1PathGeometry> wave;
            if (SUCCEEDED(d2dFactory_->CreatePathGeometry(&wave))) {
                ComPtr<ID2D1GeometrySink> sink;
                if (SUCCEEDED(wave->Open(&sink))) {
                    float a = 42.0f * kPi / 180.0f;
                    D2D1_POINT_2F p1 = D2D1::Point2F(cx + 1.0f + r * std::cos(-a), cy + r * std::sin(-a));
                    D2D1_POINT_2F p2 = D2D1::Point2F(cx + 1.0f + r * std::cos(a), cy + r * std::sin(a));
                    sink->BeginFigure(p1, D2D1_FIGURE_BEGIN_HOLLOW);
                    D2D1_ARC_SEGMENT arc{};
                    arc.point = p2;
                    arc.size = D2D1::SizeF(r, r);
                    arc.sweepDirection = D2D1_SWEEP_DIRECTION_CLOCKWISE;
                    arc.arcSize = D2D1_ARC_SIZE_SMALL;
                    sink->AddArc(arc);
                    sink->EndFigure(D2D1_FIGURE_END_OPEN);
                    sink->Close();
                    d2dContext_->DrawGeometry(wave.Get(), brush_.Get(), 1.35f);
                }
            }
        };
        drawWave(3.2f);
        if (volume > 45.0) {
            drawWave(5.8f);
        }
    }
}

void Renderer::render(const UiModel& model) {
    if (!d2dContext_ || !swapChain_) return;

    const bool dark = model.darkMode;
    const D2D1_COLOR_F accent = dark ? rgba(66, 133, 244) : rgba(26, 115, 232);
    const D2D1_COLOR_F accentHover = dark ? rgba(102, 157, 246) : rgba(43, 125, 233);
    const D2D1_COLOR_F accentSoft = dark ? rgba(66, 133, 244, 0.22f) : rgba(26, 115, 232, 0.14f);
    const D2D1_COLOR_F textPrimary = dark ? rgba(246, 248, 252, 0.96f) : rgba(22, 25, 31, 0.95f);
    const D2D1_COLOR_F textSecondary = dark ? rgba(212, 218, 228, 0.80f) : rgba(68, 76, 88, 0.84f);
    const D2D1_COLOR_F textTertiary = dark ? rgba(182, 190, 204, 0.62f) : rgba(94, 102, 116, 0.74f);
    const D2D1_COLOR_F trackBg = dark ? rgba(255, 255, 255, 0.18f) : rgba(0, 0, 0, 0.14f);
    const D2D1_COLOR_F pillBg = dark ? rgba(255, 255, 255, 0.09f) : rgba(0, 0, 0, 0.06f);
    const D2D1_COLOR_F hoverBg = dark ? rgba(255, 255, 255, 0.14f) : rgba(0, 0, 0, 0.09f);
    const D2D1_COLOR_F closeHoverBg = rgba(220, 53, 69, 0.88f);
    const D2D1_COLOR_F popoverBg = dark ? rgba(32, 36, 44, 0.97f) : rgba(252, 253, 255, 0.98f);
    const D2D1_COLOR_F popoverBorder = dark ? rgba(255, 255, 255, 0.16f) : rgba(0, 0, 0, 0.11f);

    d2dContext_->BeginDraw();
    d2dContext_->SetTransform(D2D1::Matrix3x2F::Identity());
    d2dContext_->Clear(D2D1::ColorF(0, 0, 0, 0));

    if (!model.acrylicActive) {
        brush_->SetColor(dark ? rgba(26, 28, 34, 0.96f) : rgba(246, 248, 252, 0.97f));
        d2dContext_->FillRectangle(D2D1::RectF(0.0f, 0.0f, kCardWidth, kCardHeight), brush_.Get());
    }

    // 1. Top-right Minimal Window Controls
    auto drawTopBtn = [&](const D2D1_RECT_F& r, bool hovered, bool isClose) {
        const float cx = (r.left + r.right) * 0.5f;
        const float cy = (r.top + r.bottom) * 0.5f;
        const float rad = (r.right - r.left) * 0.5f;
        if (hovered) {
            brush_->SetColor(isClose ? closeHoverBg : hoverBg);
            d2dContext_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), rad, rad), brush_.Get());
        }
        brush_->SetColor((hovered && isClose) ? rgba(255, 255, 255, 0.98f) : textSecondary);
        if (isClose) {
            const float d = 4.2f;
            d2dContext_->DrawLine(D2D1::Point2F(cx - d, cy - d), D2D1::Point2F(cx + d, cy + d), brush_.Get(), 1.45f);
            d2dContext_->DrawLine(D2D1::Point2F(cx + d, cy - d), D2D1::Point2F(cx - d, cy + d), brush_.Get(), 1.45f);
        } else {
            d2dContext_->DrawLine(D2D1::Point2F(cx - 4.5f, cy + 0.5f), D2D1::Point2F(cx + 4.5f, cy + 0.5f), brush_.Get(), 1.45f);
        }
    };
    drawTopBtn(minBtnRect(), model.hovered == UiHit::MinimizeBtn, false);
    drawTopBtn(closeBtnRect(), model.hovered == UiHit::CloseBtn, true);

    // 2. Left Album Art (108x108 at x=24..132, y=24..132, exact vertical center y=78.0)
    const D2D1_RECT_F aRect = artRect();
    const D2D1_ROUNDED_RECT aRounded = D2D1::RoundedRect(aRect, 12.0f, 12.0f);

    ComPtr<ID2D1RoundedRectangleGeometry> artClipGeo;
    if (SUCCEEDED(d2dFactory_->CreateRoundedRectangleGeometry(aRounded, &artClipGeo))) {
        ComPtr<ID2D1Layer> layer;
        if (SUCCEEDED(d2dContext_->CreateLayer(&layer))) {
            d2dContext_->PushLayer(
                D2D1::LayerParameters(aRect, artClipGeo.Get(), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE),
                layer.Get());

            if (albumArtBitmap_) {
                D2D1_SIZE_F bmpSize = albumArtBitmap_->GetSize();
                float srcSide = std::min(bmpSize.width, bmpSize.height);
                float sx = (bmpSize.width - srcSide) * 0.5f;
                float sy = (bmpSize.height - srcSide) * 0.5f;
                D2D1_RECT_F srcRect = D2D1::RectF(sx, sy, sx + srcSide, sy + srcSide);
                d2dContext_->DrawBitmap(
                    albumArtBitmap_.Get(), aRect, 1.0f,
                    D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, srcRect);
            } else {
                brush_->SetColor(dark ? rgba(42, 48, 60, 0.78f) : rgba(222, 231, 245, 0.84f));
                d2dContext_->FillRectangle(aRect, brush_.Get());

                brush_->SetColor(accent);
                const float cx = (aRect.left + aRect.right) * 0.5f;
                const float cy = (aRect.top + aRect.bottom) * 0.5f;
                d2dContext_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx - 8.5f, cy + 12.5f), 8.0f, 5.8f), brush_.Get());
                d2dContext_->DrawLine(D2D1::Point2F(cx - 1.5f, cy + 12.5f), D2D1::Point2F(cx - 1.5f, cy - 16.5f), brush_.Get(), 2.8f);
                d2dContext_->DrawLine(D2D1::Point2F(cx - 1.5f, cy - 16.5f), D2D1::Point2F(cx + 15.0f, cy - 10.5f), brush_.Get(), 3.4f);
            }

            d2dContext_->PopLayer();
        }
    }

    brush_->SetColor(dark ? rgba(255, 255, 255, 0.14f) : rgba(0, 0, 0, 0.09f));
    d2dContext_->DrawRoundedRectangle(aRounded, brush_.Get(), 1.0f);

    // 3. Right Song Tag Stack — vertically middle-aligned with Album Art (both centered at y=78.0!)
    //    Title (39..61) + Artist · Album (65..83) + Audio Spec Pill (95..117) -> center = (39+117)/2 = 78.0
    const std::wstring titleText = model.title.empty() ? L"Boring Audio Player" : model.title;
    if (titleFmt_) {
        brush_->SetColor(textPrimary);
        d2dContext_->DrawText(
            titleText.c_str(), static_cast<UINT32>(titleText.size()),
            titleFmt_.Get(), D2D1::RectF(148.0f, 39.0f, 436.0f, 61.0f), brush_.Get());
    }
    if (subFmt_ && !model.subtitle.empty()) {
        brush_->SetColor(textSecondary);
        d2dContext_->DrawText(
            model.subtitle.c_str(), static_cast<UINT32>(model.subtitle.size()),
            subFmt_.Get(), D2D1::RectF(148.0f, 65.0f, 436.0f, 83.0f), brush_.Get());
    }
    if (techFmt_ && !model.techInfoLine.empty()) {
        ComPtr<IDWriteTextLayout> layout;
        float textWidth = 150.0f;
        if (SUCCEEDED(dwriteFactory_->CreateTextLayout(
                model.techInfoLine.c_str(),
                static_cast<UINT32>(model.techInfoLine.size()),
                techFmt_.Get(),
                272.0f,
                22.0f,
                &layout)) && layout) {
            DWRITE_TEXT_METRICS metrics{};
            if (SUCCEEDED(layout->GetMetrics(&metrics))) {
                textWidth = metrics.widthIncludingTrailingWhitespace;
            }
        }

        float pillW = std::clamp(textWidth + 20.0f, 58.0f, 288.0f);
        D2D1_RECT_F pillR = D2D1::RectF(148.0f, 95.0f, 148.0f + pillW, 117.0f);

        brush_->SetColor(pillBg);
        d2dContext_->FillRoundedRectangle(D2D1::RoundedRect(pillR, 6.5f, 6.5f), brush_.Get());

        brush_->SetColor(textSecondary);
        d2dContext_->DrawText(
            model.techInfoLine.c_str(), static_cast<UINT32>(model.techInfoLine.size()),
            techFmt_.Get(), D2D1::RectF(pillR.left + 8.0f, pillR.top, pillR.right - 8.0f, pillR.bottom), brush_.Get());
    }

    // 4. Full-Width Clean Seekbar + Stacked Start / End Timestamps
    {
        D2D1_RECT_F sRect = seekTrackRect();
        const bool active = (model.hovered == UiHit::SeekBar || model.scrubbingSeek);
        const float midY = (sRect.top + sRect.bottom) * 0.5f;
        const float halfH = active ? 2.7f : 2.1f;
        D2D1_RECT_F bar = D2D1::RectF(sRect.left, midY - halfH, sRect.right, midY + halfH);

        brush_->SetColor(trackBg);
        d2dContext_->FillRoundedRectangle(D2D1::RoundedRect(bar, halfH, halfH), brush_.Get());

        double ratio = (model.duration > 0.0) ? std::clamp(model.position / model.duration, 0.0, 1.0) : 0.0;
        float fillRight = bar.left + static_cast<float>((bar.right - bar.left) * ratio);
        if (fillRight > bar.left + 1.0f) {
            D2D1_RECT_F fillBar = D2D1::RectF(bar.left, bar.top, fillRight, bar.bottom);
            brush_->SetColor(accent);
            d2dContext_->FillRoundedRectangle(D2D1::RoundedRect(fillBar, halfH, halfH), brush_.Get());
        }

        const float thumbR = active ? 6.0f : 4.9f;
        brush_->SetColor(active ? accentHover : accent);
        d2dContext_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(fillRight, midY), thumbR, thumbR), brush_.Get());
        brush_->SetColor(rgba(255, 255, 255, 0.94f));
        d2dContext_->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(fillRight, midY), thumbR - 0.9f, thumbR - 0.9f), brush_.Get(), 1.35f);
    }

    if (timeLeftFmt_ && timeRightFmt_) {
        std::wstring elapsedStr = formatTime(model.position);
        std::wstring totalStr = formatTime(model.duration);
        brush_->SetColor(textTertiary);
        d2dContext_->DrawText(
            elapsedStr.c_str(), static_cast<UINT32>(elapsedStr.size()),
            timeLeftFmt_.Get(), D2D1::RectF(24.0f, 163.0f, 110.0f, 179.0f), brush_.Get());
        d2dContext_->DrawText(
            totalStr.c_str(), static_cast<UINT32>(totalStr.size()),
            timeRightFmt_.Get(), D2D1::RectF(350.0f, 163.0f, 436.0f, 179.0f), brush_.Get());
    }

    // 5. Symmetrical Bottom Control Row (row_cy = 212)
    // 5a. Left: Speed Pill (cx = 78.0, exact center below Speed Popover!)
    {
        const D2D1_RECT_F sBtn = speedBtnRect();
        const bool highlight = model.speedPopoverOpen || std::abs(model.speed - 1.0) > 0.01;
        brush_->SetColor(model.speedPopoverOpen ? accentSoft : (model.hovered == UiHit::SpeedBtn ? hoverBg : pillBg));
        d2dContext_->FillRoundedRectangle(D2D1::RoundedRect(sBtn, 8.0f, 8.0f), brush_.Get());

        D2D1_COLOR_F fg = highlight ? accent : textSecondary;
        drawGaugeIcon(sBtn.left + 15.0f, (sBtn.top + sBtn.bottom) * 0.5f, fg);

        if (pillFmt_) {
            std::wstring spStr = formatSpeed(model.speed);
            brush_->SetColor(fg);
            d2dContext_->DrawText(
                spStr.c_str(), static_cast<UINT32>(spStr.size()),
                pillFmt_.Get(), D2D1::RectF(sBtn.left + 25.0f, sBtn.top, sBtn.right - 4.0f, sBtn.bottom), brush_.Get());
        }
    }

    // 5b. Center-Left: -10s Button (fixed mirror-symmetric arc centered at cx=172, cy=212)
    {
        const D2D1_RECT_F bRect = back10BtnRect();
        const float cx = (bRect.left + bRect.right) * 0.5f;
        const float cy = (bRect.top + bRect.bottom) * 0.5f;
        if (model.hovered == UiHit::SeekBack10Btn) {
            brush_->SetColor(hoverBg);
            d2dContext_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 16.0f, 16.0f), brush_.Get());
        }
        drawSeek10Icon(cx, cy, false, model.hovered == UiHit::SeekBack10Btn ? textPrimary : textSecondary);
    }

    // 5c. Exact Center: Pixel Blue Play / Pause Pill (cx = 230, cy = 212)
    {
        const D2D1_RECT_F pRect = playBtnRect();
        const float cx = (pRect.left + pRect.right) * 0.5f;
        const float cy = (pRect.top + pRect.bottom) * 0.5f;

        brush_->SetColor(model.hovered == UiHit::PlayPauseBtn ? accentHover : accent);
        d2dContext_->FillRoundedRectangle(D2D1::RoundedRect(pRect, 20.0f, 20.0f), brush_.Get());

        brush_->SetColor(rgba(255, 255, 255, 0.98f));
        if (model.paused) {
            ComPtr<ID2D1PathGeometry> playTri;
            if (SUCCEEDED(d2dFactory_->CreatePathGeometry(&playTri))) {
                ComPtr<ID2D1GeometrySink> sink;
                if (SUCCEEDED(playTri->Open(&sink))) {
                    sink->BeginFigure(D2D1::Point2F(cx - 4.2f, cy - 6.8f), D2D1_FIGURE_BEGIN_FILLED);
                    sink->AddLine(D2D1::Point2F(cx - 4.2f, cy + 6.8f));
                    sink->AddLine(D2D1::Point2F(cx + 6.8f, cy));
                    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                    sink->Close();
                    d2dContext_->FillGeometry(playTri.Get(), brush_.Get());
                }
            }
        } else {
            d2dContext_->FillRoundedRectangle(
                D2D1::RoundedRect(D2D1::RectF(cx - 5.4f, cy - 6.4f, cx - 1.6f, cy + 6.4f), 1.3f, 1.3f),
                brush_.Get());
            d2dContext_->FillRoundedRectangle(
                D2D1::RoundedRect(D2D1::RectF(cx + 1.6f, cy - 6.4f, cx + 5.4f, cy + 6.4f), 1.3f, 1.3f),
                brush_.Get());
        }
    }

    // 5d. Center-Right: +10s Button (cx = 288, cy = 212)
    {
        const D2D1_RECT_F fRect = fwd10BtnRect();
        const float cx = (fRect.left + fRect.right) * 0.5f;
        const float cy = (fRect.top + fRect.bottom) * 0.5f;
        if (model.hovered == UiHit::SeekFwd10Btn) {
            brush_->SetColor(hoverBg);
            d2dContext_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 16.0f, 16.0f), brush_.Get());
        }
        drawSeek10Icon(cx, cy, true, model.hovered == UiHit::SeekFwd10Btn ? textPrimary : textSecondary);
    }

    // 5e. Right: Volume Icon (cx = 382.0, exact center below Volume Popover!)
    {
        const D2D1_RECT_F vBtn = volBtnRect();
        const float cx = (vBtn.left + vBtn.right) * 0.5f;
        const float cy = (vBtn.top + vBtn.bottom) * 0.5f;
        if (model.volumePopoverOpen) {
            brush_->SetColor(accentSoft);
            d2dContext_->FillRoundedRectangle(D2D1::RoundedRect(vBtn, 8.0f, 8.0f), brush_.Get());
        } else if (model.hovered == UiHit::VolumeBtn) {
            brush_->SetColor(hoverBg);
            d2dContext_->FillRoundedRectangle(D2D1::RoundedRect(vBtn, 8.0f, 8.0f), brush_.Get());
        }
        D2D1_COLOR_F fg = model.volumePopoverOpen ? accent : (model.muted ? textTertiary : textSecondary);
        drawSpeakerIcon(cx, cy, model.volume, model.muted, fg);
    }

    // 6. Horizontal Speed Slider Popover — centered directly above Speed Icon (cx = 78.0)
    if (model.speedPopoverOpen) {
        const D2D1_RECT_F pop = speedPopoverRect();
        const D2D1_ROUNDED_RECT popRR = D2D1::RoundedRect(pop, 10.0f, 10.0f);
        brush_->SetColor(popoverBg);
        d2dContext_->FillRoundedRectangle(popRR, brush_.Get());
        brush_->SetColor(popoverBorder);
        d2dContext_->DrawRoundedRectangle(popRR, brush_.Get(), 1.0f);

        const D2D1_RECT_F tr = speedSliderTrack();
        const float midY = (tr.top + tr.bottom) * 0.5f;
        const bool active = (model.hovered == UiHit::SpeedSlider || model.scrubbingSpeed);
        const float hh = active ? 2.3f : 1.9f;
        D2D1_RECT_F bar = D2D1::RectF(tr.left, midY - hh, tr.right, midY + hh);

        brush_->SetColor(trackBg);
        d2dContext_->FillRoundedRectangle(D2D1::RoundedRect(bar, hh, hh), brush_.Get());

        // Center notch at exact 50% (1.0x)
        float xMid = (bar.left + bar.right) * 0.5f;
        brush_->SetColor(textTertiary);
        d2dContext_->DrawLine(D2D1::Point2F(xMid, midY - 4.5f), D2D1::Point2F(xMid, midY + 4.5f), brush_.Get(), 1.0f);

        double ratio = speedToRatio(model.speed);
        float fillRight = bar.left + static_cast<float>((bar.right - bar.left) * ratio);
        if (fillRight > bar.left + 0.5f) {
            brush_->SetColor(accent);
            d2dContext_->FillRoundedRectangle(
                D2D1::RoundedRect(D2D1::RectF(bar.left, bar.top, fillRight, bar.bottom), hh, hh), brush_.Get());
        }

        const float thumbR = active ? 5.4f : 4.7f;
        brush_->SetColor(active ? accentHover : accent);
        d2dContext_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(fillRight, midY), thumbR, thumbR), brush_.Get());
        brush_->SetColor(rgba(255, 255, 255, 0.94f));
        d2dContext_->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(fillRight, midY), thumbR - 0.8f, thumbR - 0.8f), brush_.Get(), 1.25f);

        if (smallValFmt_) {
            std::wstring spStr = formatSpeed(model.speed);
            brush_->SetColor(textPrimary);
            d2dContext_->DrawText(
                spStr.c_str(), static_cast<UINT32>(spStr.size()),
                smallValFmt_.Get(), D2D1::RectF(tr.right + 4.0f, pop.top, pop.right - 4.0f, pop.bottom), brush_.Get());
        }
    }

    // 7. Horizontal Volume Slider Popover — centered directly above Volume Icon (cx = 382.0)
    if (model.volumePopoverOpen) {
        const D2D1_RECT_F pop = volPopoverRect();
        const D2D1_ROUNDED_RECT popRR = D2D1::RoundedRect(pop, 10.0f, 10.0f);
        brush_->SetColor(popoverBg);
        d2dContext_->FillRoundedRectangle(popRR, brush_.Get());
        brush_->SetColor(popoverBorder);
        d2dContext_->DrawRoundedRectangle(popRR, brush_.Get(), 1.0f);

        const D2D1_RECT_F tr = volSliderTrack();
        const float midY = (tr.top + tr.bottom) * 0.5f;
        const bool active = (model.hovered == UiHit::VolumeSlider || model.scrubbingVolume);
        const float hh = active ? 2.3f : 1.9f;
        D2D1_RECT_F bar = D2D1::RectF(tr.left, midY - hh, tr.right, midY + hh);

        brush_->SetColor(trackBg);
        d2dContext_->FillRoundedRectangle(D2D1::RoundedRect(bar, hh, hh), brush_.Get());

        double ratio = model.muted ? 0.0 : std::clamp(model.volume / 100.0, 0.0, 1.0);
        float fillRight = bar.left + static_cast<float>((bar.right - bar.left) * ratio);
        if (fillRight > bar.left + 0.5f) {
            brush_->SetColor(accent);
            d2dContext_->FillRoundedRectangle(
                D2D1::RoundedRect(D2D1::RectF(bar.left, bar.top, fillRight, bar.bottom), hh, hh), brush_.Get());
        }

        const float thumbR = active ? 5.4f : 4.7f;
        brush_->SetColor(active ? accentHover : accent);
        d2dContext_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(fillRight, midY), thumbR, thumbR), brush_.Get());
        brush_->SetColor(rgba(255, 255, 255, 0.94f));
        d2dContext_->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(fillRight, midY), thumbR - 0.8f, thumbR - 0.8f), brush_.Get(), 1.25f);

        if (smallValFmt_) {
            int pct = model.muted ? 0 : static_cast<int>(std::lround(model.volume));
            std::wstring vStr = std::to_wstring(pct) + L"%";
            brush_->SetColor(textPrimary);
            d2dContext_->DrawText(
                vStr.c_str(), static_cast<UINT32>(vStr.size()),
                smallValFmt_.Get(), D2D1::RectF(tr.right + 4.0f, pop.top, pop.right - 4.0f, pop.bottom), brush_.Get());
        }
    }

    HRESULT hr = d2dContext_->EndDraw();
    if (SUCCEEDED(hr)) {
        swapChain_->Present(1, 0);
    }
}
