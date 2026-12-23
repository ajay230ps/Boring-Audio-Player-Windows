#pragma once

#include <windows.h>
#include <mpv/client.h>

#include <cstdint>
#include <functional>
#include <string>

struct PlaybackState {
    double position = 0.0;
    double duration = 0.0;
    double volume = 100.0;
    double speed = 1.0;
    bool paused = false;
    bool muted = false;
    bool loaded = false;
    int mpvSampleRateHz = 0;
    int mpvBitrateKbps = 0;
    std::wstring mpvTitle;
    std::wstring mpvArtist;
    std::wstring mpvAlbum;
};

class AudioEngine {
public:
    static constexpr double kMinSpeed = 0.25;
    static constexpr double kMaxSpeed = 2.00;

    AudioEngine() = default;
    ~AudioEngine();

    AudioEngine(const AudioEngine&) = delete;
    AudioEngine& operator=(const AudioEngine&) = delete;

    bool initialize(HWND notifyHwnd, UINT wakeupMsg, std::wstring& outError);
    void shutdown();

    bool loadFile(const std::wstring& filePath);
    void togglePause();
    void setPaused(bool paused);
    void stop();
    void seekAbsolute(double seconds);
    void seekRelative(double deltaSeconds);
    void setVolume(double volume0To100);
    void adjustVolume(double delta);
    void toggleMute();
    void setSpeed(double speed);
    void adjustSpeed(double delta);

    void processEvents(
        const std::function<void()>& onStateChanged,
        const std::function<void()>& onMetadataUpdated,
        const std::function<void()>& onPlaybackFinished,
        const std::function<void(const std::wstring&)>& onLoadError);

    const PlaybackState& state() const { return state_; }

private:
    static void wakeupThunk(void* ctx);
    bool loadMpvDll(std::wstring& outError);
    static std::string wideToUtf8(const std::wstring& w);
    static std::wstring utf8ToWide(const char* s);

    HMODULE dll_ = nullptr;
    mpv_handle* mpv_ = nullptr;
    HWND notifyHwnd_ = nullptr;
    UINT wakeupMsg_ = 0;
    PlaybackState state_{};

    using fn_mpv_create = mpv_handle* (*)();
    using fn_mpv_set_option_string = int (*)(mpv_handle*, const char*, const char*);
    using fn_mpv_initialize = int (*)(mpv_handle*);
    using fn_mpv_command = int (*)(mpv_handle*, const char**);
    using fn_mpv_command_async = int (*)(mpv_handle*, uint64_t, const char**);
    using fn_mpv_set_property = int (*)(mpv_handle*, const char*, mpv_format, void*);
    using fn_mpv_set_property_async = int (*)(mpv_handle*, uint64_t, const char*, mpv_format, void*);
    using fn_mpv_observe_property = int (*)(mpv_handle*, uint64_t, const char*, mpv_format);
    using fn_mpv_wait_event = mpv_event* (*)(mpv_handle*, double);
    using fn_mpv_set_wakeup_callback = void (*)(mpv_handle*, void (*)(void*), void*);
    using fn_mpv_terminate_destroy = void (*)(mpv_handle*);
    using fn_mpv_error_string = const char* (*)(int);

    fn_mpv_create p_mpv_create_ = nullptr;
    fn_mpv_set_option_string p_mpv_set_option_string_ = nullptr;
    fn_mpv_initialize p_mpv_initialize_ = nullptr;
    fn_mpv_command p_mpv_command_ = nullptr;
    fn_mpv_command_async p_mpv_command_async_ = nullptr;
    fn_mpv_set_property p_mpv_set_property_ = nullptr;
    fn_mpv_set_property_async p_mpv_set_property_async_ = nullptr;
    fn_mpv_observe_property p_mpv_observe_property_ = nullptr;
    fn_mpv_wait_event p_mpv_wait_event_ = nullptr;
    fn_mpv_set_wakeup_callback p_mpv_set_wakeup_callback_ = nullptr;
    fn_mpv_terminate_destroy p_mpv_terminate_destroy_ = nullptr;
    fn_mpv_error_string p_mpv_error_string_ = nullptr;
};
