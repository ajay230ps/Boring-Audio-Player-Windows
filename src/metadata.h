#pragma once

#include <cstdint>
#include <string>
#include <vector>

struct TrackMetadata {
    std::wstring title;
    std::wstring artist;
    std::wstring album;
    std::wstring formatLabel;
    std::vector<uint8_t> coverArt;
    std::wstring coverMime;
    double durationSeconds = 0.0;
    int bitsPerSample = 0;
    int sampleRateHz = 0;
    int bitrateKbps = 0;
};

namespace metadata {
TrackMetadata extractFromFile(const std::wstring& filePath);
std::wstring filenameWithoutExtension(const std::wstring& filePath);
std::wstring uppercaseExtension(const std::wstring& filePath);
std::wstring buildTechInfoLine(
    const std::wstring& formatLabel,
    int bitsPerSample,
    int sampleRateHz,
    int bitrateKbps);
std::wstring buildQualityBadge(
    const std::wstring& formatLabel,
    int bitsPerSample,
    int sampleRateHz,
    int bitrateKbps);
} // namespace metadata
