#include "smtc.h"

#include <unknwn.h>
#include <shcore.h>
#include <shlwapi.h>
#include <systemmediatransportcontrolsinterop.h>

#ifdef GetCurrentTime
#undef GetCurrentTime
#endif

#include <winrt/base.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.h>
#include <winrt/Windows.Storage.Streams.h>

#include <algorithm>
#include <chrono>
#include <cmath>

using namespace winrt::Windows::Foundation;
using namespace winrt::Windows::Media;
using namespace winrt::Windows::Storage::Streams;

struct SmtcController::Impl {
    HWND hwnd = nullptr;
    UINT commandMsg = 0;
    SystemMediaTransportControls smtc{ nullptr };
    IRandomAccessStream thumbnailStream{ nullptr };
    winrt::event_token buttonToken{};
    double lastTimelinePush = -10.0;
    double lastDurationPush = -1.0;
};

SmtcController::SmtcController() : impl_(new Impl()) {}

SmtcController::~SmtcController() {
    shutdown();
    delete impl_;
    impl_ = nullptr;
}

bool SmtcController::initialize(HWND hwnd, UINT commandMsg) {
    if (!impl_) return false;
    impl_->hwnd = hwnd;
    impl_->commandMsg = commandMsg;

    try {
        auto interop = winrt::get_activation_factory<
            SystemMediaTransportControls,
            ISystemMediaTransportControlsInterop>();

        winrt::check_hresult(interop->GetForWindow(
            hwnd,
            winrt::guid_of<SystemMediaTransportControls>(),
            winrt::put_abi(impl_->smtc)));

        impl_->smtc.IsEnabled(true);
        impl_->smtc.IsPlayEnabled(true);
        impl_->smtc.IsPauseEnabled(true);
        impl_->smtc.IsStopEnabled(true);
        impl_->smtc.IsNextEnabled(false);
        impl_->smtc.IsPreviousEnabled(false);

        HWND targetHwnd = hwnd;
        UINT msg = commandMsg;
        impl_->buttonToken = impl_->smtc.ButtonPressed(
            [targetHwnd, msg](SystemMediaTransportControls const&,
                              SystemMediaTransportControlsButtonPressedEventArgs const& args) {
                switch (args.Button()) {
                case SystemMediaTransportControlsButton::Play:
                    PostMessageW(targetHwnd, msg, static_cast<WPARAM>(SmtcCommand::Play), 0);
                    break;
                case SystemMediaTransportControlsButton::Pause:
                    PostMessageW(targetHwnd, msg, static_cast<WPARAM>(SmtcCommand::Pause), 0);
                    break;
                case SystemMediaTransportControlsButton::Stop:
                    PostMessageW(targetHwnd, msg, static_cast<WPARAM>(SmtcCommand::Stop), 0);
                    break;
                default:
                    break;
                }
            });

        return true;
    } catch (...) {
        impl_->smtc = nullptr;
        return false;
    }
}

void SmtcController::shutdown() {
    if (!impl_ || !impl_->smtc) return;
    try {
        if (impl_->buttonToken.value != 0) {
            impl_->smtc.ButtonPressed(impl_->buttonToken);
            impl_->buttonToken = {};
        }
        impl_->smtc.PlaybackStatus(MediaPlaybackStatus::Closed);
        impl_->smtc.IsEnabled(false);
        impl_->thumbnailStream = nullptr;
        impl_->smtc = nullptr;
    } catch (...) {
        impl_->smtc = nullptr;
    }
}

void SmtcController::updateMetadata(
    const std::wstring& title,
    const std::wstring& artist,
    const std::wstring& album,
    const std::vector<uint8_t>& coverArtBytes) {
    if (!impl_ || !impl_->smtc) return;

    try {
        auto updater = impl_->smtc.DisplayUpdater();
        updater.ClearAll();
        updater.Type(MediaPlaybackType::Music);

        auto music = updater.MusicProperties();
        music.Title(title.empty() ? L"Unknown Track" : title);
        music.Artist(artist);
        music.AlbumTitle(album);

        impl_->thumbnailStream = nullptr;
        if (!coverArtBytes.empty()) {
            IStream* memStream = SHCreateMemStream(
                coverArtBytes.data(),
                static_cast<UINT>(coverArtBytes.size()));
            if (memStream) {
                IRandomAccessStream ras{ nullptr };
                HRESULT hr = CreateRandomAccessStreamOverStream(
                    memStream,
                    BSOS_DEFAULT,
                    winrt::guid_of<IRandomAccessStream>(),
                    winrt::put_abi(ras));
                memStream->Release();
                if (SUCCEEDED(hr) && ras) {
                    impl_->thumbnailStream = ras;
                    updater.Thumbnail(RandomAccessStreamReference::CreateFromStream(ras));
                }
            }
        }

        updater.Update();
    } catch (...) {
    }
}

void SmtcController::updatePlaybackState(bool playing) {
    if (!impl_ || !impl_->smtc) return;
    try {
        impl_->smtc.PlaybackStatus(playing ? MediaPlaybackStatus::Playing : MediaPlaybackStatus::Paused);
    } catch (...) {
    }
}

void SmtcController::updateTimeline(double positionSec, double durationSec, bool force) {
    if (!impl_ || !impl_->smtc || durationSec <= 0.0) return;

    if (!force &&
        std::abs(positionSec - impl_->lastTimelinePush) < 1.0 &&
        std::abs(durationSec - impl_->lastDurationPush) < 0.5) {
        return;
    }

    try {
        SystemMediaTransportControlsTimelineProperties timeline;
        auto toTs = [](double sec) {
            auto ms = std::chrono::milliseconds(static_cast<int64_t>(std::max(0.0, sec) * 1000.0));
            return std::chrono::duration_cast<TimeSpan>(ms);
        };
        timeline.StartTime(TimeSpan{ 0 });
        timeline.MinSeekTime(TimeSpan{ 0 });
        timeline.Position(toTs(std::clamp(positionSec, 0.0, durationSec)));
        timeline.EndTime(toTs(durationSec));
        timeline.MaxSeekTime(toTs(durationSec));

        impl_->smtc.UpdateTimelineProperties(timeline);
        impl_->lastTimelinePush = positionSec;
        impl_->lastDurationPush = durationSec;
    } catch (...) {
    }
}
