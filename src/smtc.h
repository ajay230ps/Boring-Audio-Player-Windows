#pragma once

#include <windows.h>

#include <cstdint>
#include <string>
#include <vector>

enum class SmtcCommand : WPARAM {
    Play = 1,
    Pause = 2,
    Stop = 3,
};

class SmtcController {
public:
    SmtcController();
    ~SmtcController();

    SmtcController(const SmtcController&) = delete;
    SmtcController& operator=(const SmtcController&) = delete;

    bool initialize(HWND hwnd, UINT commandMsg);
    void shutdown();

    void updateMetadata(
        const std::wstring& title,
        const std::wstring& artist,
        const std::wstring& album,
        const std::vector<uint8_t>& coverArtBytes);

    void updatePlaybackState(bool playing);
    void updateTimeline(double positionSec, double durationSec, bool force = false);

private:
    struct Impl;
    Impl* impl_ = nullptr;
};
