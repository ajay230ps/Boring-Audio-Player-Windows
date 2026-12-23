#include "audio_engine.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>

namespace fs = std::filesystem;

namespace {
enum : uint64_t {
    PROP_TIME_POS = 1,
    PROP_DURATION = 2,
    PROP_PAUSE = 3,
    PROP_VOLUME = 4,
    PROP_MUTE = 5,
    PROP_SPEED = 6,
    PROP_MEDIA_TITLE = 7,
    PROP_META_ARTIST = 8,
    PROP_META_ALBUM = 9,
    PROP_SAMPLE_RATE = 10,
    PROP_AUDIO_BITRATE = 11,
};
} // namespace

AudioEngine::~AudioEngine() {
    shutdown();
}

std::string AudioEngine::wideToUtf8(const std::wstring& w) {
    if (w.empty()) return {};
    int needed = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (needed <= 0) return {};
    std::string out(static_cast<size_t>(needed), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), out.data(), needed, nullptr, nullptr);
    return out;
}

std::wstring AudioEngine::utf8ToWide(const char* s) {
    if (!s || !*s) return {};
    int needed = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    if (needed <= 1) return {};
    std::wstring out(static_cast<size_t>(needed - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s, -1, out.data(), needed);
    return out;
}

bool AudioEngine::loadMpvDll(std::wstring& outError) {
    wchar_t exePath[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    fs::path dir = fs::path(exePath).parent_path();

    const wchar_t* candidates[] = { L"libmpv-2.dll", L"mpv-2.dll", L"mpv-1.dll" };
    for (const wchar_t* name : candidates) {
        fs::path full = dir / name;
        dll_ = LoadLibraryW(full.c_str());
        if (dll_) break;
    }
    if (!dll_) {
        for (const wchar_t* name : candidates) {
            dll_ = LoadLibraryW(name);
            if (dll_) break;
        }
    }

    if (!dll_) {
        outError = L"Could not load libmpv-2.dll.\nMake sure libmpv-2.dll is in the same folder as BoringAudioPlayer.exe.";
        return false;
    }

#define RESOLVE_MPV(fn)                                                                      \
    p_##fn##_ = reinterpret_cast<fn_##fn>(GetProcAddress(dll_, #fn));                        \
    if (!p_##fn##_) {                                                                        \
        outError = L"Incompatible libmpv-2.dll: missing symbol " + utf8ToWide(#fn);          \
        return false;                                                                        \
    }

    RESOLVE_MPV(mpv_create);
    RESOLVE_MPV(mpv_set_option_string);
    RESOLVE_MPV(mpv_initialize);
    RESOLVE_MPV(mpv_command);
    RESOLVE_MPV(mpv_command_async);
    RESOLVE_MPV(mpv_set_property);
    RESOLVE_MPV(mpv_set_property_async);
    RESOLVE_MPV(mpv_observe_property);
    RESOLVE_MPV(mpv_wait_event);
    RESOLVE_MPV(mpv_set_wakeup_callback);
    RESOLVE_MPV(mpv_terminate_destroy);
    RESOLVE_MPV(mpv_error_string);
#undef RESOLVE_MPV

    return true;
}

void AudioEngine::wakeupThunk(void* ctx) {
    auto* self = static_cast<AudioEngine*>(ctx);
    if (self && self->notifyHwnd_) {
        PostMessageW(self->notifyHwnd_, self->wakeupMsg_, 0, 0);
    }
}

bool AudioEngine::initialize(HWND notifyHwnd, UINT wakeupMsg, std::wstring& outError) {
    notifyHwnd_ = notifyHwnd;
    wakeupMsg_ = wakeupMsg;

    if (!loadMpvDll(outError)) {
        return false;
    }

    mpv_ = p_mpv_create_();
    if (!mpv_) {
        outError = L"Failed to create libmpv instance.";
        return false;
    }

    // Strictly isolated, audio-only, fast startup (never reads global mpv.conf)
    p_mpv_set_option_string_(mpv_, "config", "no");
    p_mpv_set_option_string_(mpv_, "load-scripts", "no");
    p_mpv_set_option_string_(mpv_, "ytdl", "no");
    p_mpv_set_option_string_(mpv_, "terminal", "no");
    p_mpv_set_option_string_(mpv_, "msg-level", "all=no");
    p_mpv_set_option_string_(mpv_, "vid", "no");
    p_mpv_set_option_string_(mpv_, "audio-display", "no");
    p_mpv_set_option_string_(mpv_, "ao", "wasapi");
    p_mpv_set_option_string_(mpv_, "audio-pitch-correction", "yes");
    p_mpv_set_option_string_(mpv_, "keep-open", "no");
    p_mpv_set_option_string_(mpv_, "idle", "yes");
    p_mpv_set_option_string_(mpv_, "audio-client-name", "Boring Audio Player");
    p_mpv_set_option_string_(mpv_, "volume-max", "100");

    int err = p_mpv_initialize_(mpv_);
    if (err < 0) {
        outError = L"Failed to initialize libmpv: " + utf8ToWide(p_mpv_error_string_(err));
        shutdown();
        return false;
    }

    p_mpv_observe_property_(mpv_, PROP_TIME_POS, "time-pos", MPV_FORMAT_DOUBLE);
    p_mpv_observe_property_(mpv_, PROP_DURATION, "duration", MPV_FORMAT_DOUBLE);
    p_mpv_observe_property_(mpv_, PROP_PAUSE, "pause", MPV_FORMAT_FLAG);
    p_mpv_observe_property_(mpv_, PROP_VOLUME, "volume", MPV_FORMAT_DOUBLE);
    p_mpv_observe_property_(mpv_, PROP_MUTE, "mute", MPV_FORMAT_FLAG);
    p_mpv_observe_property_(mpv_, PROP_SPEED, "speed", MPV_FORMAT_DOUBLE);
    p_mpv_observe_property_(mpv_, PROP_MEDIA_TITLE, "media-title", MPV_FORMAT_STRING);
    p_mpv_observe_property_(mpv_, PROP_META_ARTIST, "metadata/by-key/artist", MPV_FORMAT_STRING);
    p_mpv_observe_property_(mpv_, PROP_META_ALBUM, "metadata/by-key/album", MPV_FORMAT_STRING);
    p_mpv_observe_property_(mpv_, PROP_SAMPLE_RATE, "audio-params/samplerate", MPV_FORMAT_INT64);
    p_mpv_observe_property_(mpv_, PROP_AUDIO_BITRATE, "audio-bitrate", MPV_FORMAT_DOUBLE);

    p_mpv_set_wakeup_callback_(mpv_, &AudioEngine::wakeupThunk, this);
    return true;
}

void AudioEngine::shutdown() {
    if (mpv_) {
        p_mpv_set_wakeup_callback_(mpv_, nullptr, nullptr);
        p_mpv_terminate_destroy_(mpv_);
        mpv_ = nullptr;
    }
    if (dll_) {
        FreeLibrary(dll_);
        dll_ = nullptr;
    }
}

bool AudioEngine::loadFile(const std::wstring& filePath) {
    if (!mpv_) return false;

    state_.position = 0.0;
    state_.duration = 0.0;
    state_.paused = false;
    state_.loaded = false;
    state_.speed = 1.0;
    state_.mpvSampleRateHz = 0;
    state_.mpvBitrateKbps = 0;
    state_.mpvTitle.clear();
    state_.mpvArtist.clear();
    state_.mpvAlbum.clear();

    int unpause = 0;
    p_mpv_set_property_async_(mpv_, 0, "pause", MPV_FORMAT_FLAG, &unpause);
    double defaultSpeed = 1.0;
    p_mpv_set_property_async_(mpv_, 0, "speed", MPV_FORMAT_DOUBLE, &defaultSpeed);

    std::string utf8 = wideToUtf8(filePath);
    const char* cmd[] = { "loadfile", utf8.c_str(), "replace", nullptr };
    return p_mpv_command_async_(mpv_, 0, cmd) >= 0;
}

void AudioEngine::togglePause() {
    setPaused(!state_.paused);
}

void AudioEngine::setPaused(bool paused) {
    if (!mpv_) return;
    int flag = paused ? 1 : 0;
    p_mpv_set_property_async_(mpv_, 0, "pause", MPV_FORMAT_FLAG, &flag);
    state_.paused = paused;
}

void AudioEngine::stop() {
    if (!mpv_) return;
    const char* cmd[] = { "stop", nullptr };
    p_mpv_command_async_(mpv_, 0, cmd);
}

void AudioEngine::seekAbsolute(double seconds) {
    if (!mpv_) return;
    double clamped = std::clamp(seconds, 0.0, std::max(0.0, state_.duration));
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.3f", clamped);
    const char* cmd[] = { "seek", buf, "absolute", nullptr };
    p_mpv_command_async_(mpv_, 0, cmd);
    state_.position = clamped;
}

void AudioEngine::seekRelative(double deltaSeconds) {
    if (!mpv_) return;
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.3f", deltaSeconds);
    const char* cmd[] = { "seek", buf, "relative", nullptr };
    p_mpv_command_async_(mpv_, 0, cmd);
}

void AudioEngine::setVolume(double volume0To100) {
    if (!mpv_) return;
    double clamped = std::clamp(volume0To100, 0.0, 100.0);
    p_mpv_set_property_async_(mpv_, 0, "volume", MPV_FORMAT_DOUBLE, &clamped);
    state_.volume = clamped;
    if (clamped > 0.0 && state_.muted) {
        int unmute = 0;
        p_mpv_set_property_async_(mpv_, 0, "mute", MPV_FORMAT_FLAG, &unmute);
        state_.muted = false;
    }
}

void AudioEngine::adjustVolume(double delta) {
    setVolume(state_.volume + delta);
}

void AudioEngine::toggleMute() {
    if (!mpv_) return;
    int flag = state_.muted ? 0 : 1;
    p_mpv_set_property_async_(mpv_, 0, "mute", MPV_FORMAT_FLAG, &flag);
    state_.muted = !state_.muted;
}

void AudioEngine::setSpeed(double speed) {
    if (!mpv_) return;
    double clamped = std::clamp(speed, kMinSpeed, kMaxSpeed);
    // Snap cleanly to 0.05 increments so 0.25, 0.5, 0.75, 1.0, 1.25, 1.5, 1.75, 2.0 are exact
    clamped = std::round(clamped * 20.0) / 20.0;
    clamped = std::clamp(clamped, kMinSpeed, kMaxSpeed);
    p_mpv_set_property_async_(mpv_, 0, "speed", MPV_FORMAT_DOUBLE, &clamped);
    state_.speed = clamped;
}

void AudioEngine::adjustSpeed(double delta) {
    setSpeed(state_.speed + delta);
}

void AudioEngine::processEvents(
    const std::function<void()>& onStateChanged,
    const std::function<void()>& onMetadataUpdated,
    const std::function<void()>& onPlaybackFinished,
    const std::function<void(const std::wstring&)>& onLoadError) {
    if (!mpv_) return;

    bool stateDirty = false;
    bool metaDirty = false;

    while (true) {
        mpv_event* ev = p_mpv_wait_event_(mpv_, 0.0);
        if (!ev || ev->event_id == MPV_EVENT_NONE) {
            break;
        }

        switch (ev->event_id) {
        case MPV_EVENT_FILE_LOADED:
            state_.loaded = true;
            stateDirty = true;
            break;

        case MPV_EVENT_END_FILE: {
            auto* ef = static_cast<mpv_event_end_file*>(ev->data);
            if (!ef) break;
            if (ef->reason == MPV_END_FILE_REASON_EOF) {
                if (onPlaybackFinished) onPlaybackFinished();
                return;
            }
            if (ef->reason == MPV_END_FILE_REASON_ERROR) {
                std::wstring err = L"Unable to play audio file: " + utf8ToWide(p_mpv_error_string_(ef->error));
                if (onLoadError) onLoadError(err);
                return;
            }
            break;
        }

        case MPV_EVENT_PROPERTY_CHANGE: {
            auto* prop = static_cast<mpv_event_property*>(ev->data);
            if (!prop || !prop->data) break;

            switch (ev->reply_userdata) {
            case PROP_TIME_POS:
                if (prop->format == MPV_FORMAT_DOUBLE) {
                    state_.position = std::max(0.0, *static_cast<double*>(prop->data));
                    stateDirty = true;
                }
                break;
            case PROP_DURATION:
                if (prop->format == MPV_FORMAT_DOUBLE) {
                    state_.duration = std::max(0.0, *static_cast<double*>(prop->data));
                    stateDirty = true;
                }
                break;
            case PROP_PAUSE:
                if (prop->format == MPV_FORMAT_FLAG) {
                    state_.paused = (*static_cast<int*>(prop->data) != 0);
                    stateDirty = true;
                }
                break;
            case PROP_VOLUME:
                if (prop->format == MPV_FORMAT_DOUBLE) {
                    state_.volume = std::clamp(*static_cast<double*>(prop->data), 0.0, 100.0);
                    stateDirty = true;
                }
                break;
            case PROP_MUTE:
                if (prop->format == MPV_FORMAT_FLAG) {
                    state_.muted = (*static_cast<int*>(prop->data) != 0);
                    stateDirty = true;
                }
                break;
            case PROP_SPEED:
                if (prop->format == MPV_FORMAT_DOUBLE) {
                    state_.speed = std::clamp(*static_cast<double*>(prop->data), kMinSpeed, kMaxSpeed);
                    stateDirty = true;
                }
                break;
            case PROP_MEDIA_TITLE:
                if (prop->format == MPV_FORMAT_STRING) {
                    const char* s = *static_cast<char**>(prop->data);
                    state_.mpvTitle = utf8ToWide(s);
                    metaDirty = true;
                }
                break;
            case PROP_META_ARTIST:
                if (prop->format == MPV_FORMAT_STRING) {
                    const char* s = *static_cast<char**>(prop->data);
                    state_.mpvArtist = utf8ToWide(s);
                    metaDirty = true;
                }
                break;
            case PROP_META_ALBUM:
                if (prop->format == MPV_FORMAT_STRING) {
                    const char* s = *static_cast<char**>(prop->data);
                    state_.mpvAlbum = utf8ToWide(s);
                    metaDirty = true;
                }
                break;
            case PROP_SAMPLE_RATE:
                if (prop->format == MPV_FORMAT_INT64) {
                    int sr = static_cast<int>(*static_cast<int64_t*>(prop->data));
                    if (sr > 0 && sr != state_.mpvSampleRateHz) {
                        state_.mpvSampleRateHz = sr;
                        metaDirty = true;
                    }
                }
                break;
            case PROP_AUDIO_BITRATE:
                if (prop->format == MPV_FORMAT_DOUBLE) {
                    double bps = *static_cast<double*>(prop->data);
                    int kbps = static_cast<int>(std::lround(bps / 1000.0));
                    if (kbps > 0 && state_.mpvBitrateKbps == 0) {
                        state_.mpvBitrateKbps = kbps;
                        metaDirty = true;
                    }
                }
                break;
            default:
                break;
            }
            break;
        }

        default:
            break;
        }
    }

    if (metaDirty && onMetadataUpdated) {
        onMetadataUpdated();
    }
    if (stateDirty && onStateChanged) {
        onStateChanged();
    }
}
