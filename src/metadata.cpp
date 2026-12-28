#include "metadata.h"

#include <algorithm>
#include <cstdio>
#include <cwctype>
#include <filesystem>

#include <aiffproperties.h>
#include <apeproperties.h>
#include <audioproperties.h>
#include <fileref.h>
#include <flacproperties.h>
#include <mp4properties.h>
#include <tag.h>
#include <tbytevector.h>
#include <tfile.h>
#include <tpropertymap.h>
#include <tvariant.h>
#include <wavpackproperties.h>
#include <wavproperties.h>

namespace fs = std::filesystem;

namespace metadata {

std::wstring filenameWithoutExtension(const std::wstring& filePath) {
    try {
        fs::path p(filePath);
        auto stem = p.stem().wstring();
        return stem.empty() ? filePath : stem;
    } catch (...) {
        return filePath;
    }
}

std::wstring uppercaseExtension(const std::wstring& filePath) {
    try {
        fs::path p(filePath);
        auto ext = p.extension().wstring();
        if (!ext.empty() && ext[0] == L'.') {
            ext.erase(ext.begin());
        }
        std::transform(ext.begin(), ext.end(), ext.begin(),
                       [](wchar_t ch) { return static_cast<wchar_t>(std::towupper(ch)); });
        return ext;
    } catch (...) {
        return L"";
    }
}

static std::wstring trimW(std::wstring s) {
    auto notSpace = [](wchar_t ch) { return !std::iswspace(ch); };
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), notSpace));
    s.erase(std::find_if(s.rbegin(), s.rend(), notSpace).base(), s.end());
    return s;
}

std::wstring buildTechInfoLine(
    const std::wstring& formatLabel,
    int bitsPerSample,
    int sampleRateHz,
    int bitrateKbps) {
    std::vector<std::wstring> parts;
    if (!formatLabel.empty()) {
        parts.push_back(formatLabel);
    }
    if (bitsPerSample > 0) {
        parts.push_back(std::to_wstring(bitsPerSample) + L"-bit");
    }
    if (sampleRateHz > 0) {
        wchar_t buf[32];
        if (sampleRateHz % 1000 == 0) {
            std::swprintf(buf, _countof(buf), L"%d kHz", sampleRateHz / 1000);
        } else {
            double khz = static_cast<double>(sampleRateHz) / 1000.0;
            std::swprintf(buf, _countof(buf), L"%.1f kHz", khz);
        }
        parts.push_back(buf);
    }
    if (bitrateKbps > 0) {
        parts.push_back(std::to_wstring(bitrateKbps) + L" kbps");
    }

    std::wstring out;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) out += L" \u00B7 ";
        out += parts[i];
    }
    return out;
}

TrackMetadata extractFromFile(const std::wstring& filePath) {
    TrackMetadata meta;
    meta.formatLabel = uppercaseExtension(filePath);

    try {
        TagLib::FileRef ref(filePath.c_str(), true, TagLib::AudioProperties::Average);
        if (!ref.isNull()) {
            if (auto* tag = ref.tag()) {
                meta.title = trimW(tag->title().toWString());
                meta.artist = trimW(tag->artist().toWString());
                meta.album = trimW(tag->album().toWString());
            }

            if (auto* props = ref.audioProperties()) {
                meta.durationSeconds = static_cast<double>(props->lengthInMilliseconds()) / 1000.0;
                meta.sampleRateHz = props->sampleRate();
                meta.bitrateKbps = props->bitrate();

                if (auto* flacP = dynamic_cast<TagLib::FLAC::Properties*>(props)) {
                    meta.bitsPerSample = flacP->bitsPerSample();
                } else if (auto* wavP = dynamic_cast<TagLib::RIFF::WAV::Properties*>(props)) {
                    meta.bitsPerSample = wavP->bitsPerSample();
                } else if (auto* aiffP = dynamic_cast<TagLib::RIFF::AIFF::Properties*>(props)) {
                    meta.bitsPerSample = aiffP->bitsPerSample();
                } else if (auto* wvP = dynamic_cast<TagLib::WavPack::Properties*>(props)) {
                    meta.bitsPerSample = wvP->bitsPerSample();
                } else if (auto* apeP = dynamic_cast<TagLib::APE::Properties*>(props)) {
                    meta.bitsPerSample = apeP->bitsPerSample();
                } else if (auto* mp4P = dynamic_cast<TagLib::MP4::Properties*>(props)) {
                    switch (mp4P->codec()) {
                    case TagLib::MP4::Properties::ALAC:
                        meta.formatLabel = L"ALAC";
                        meta.bitsPerSample = mp4P->bitsPerSample();
                        break;
                    case TagLib::MP4::Properties::FLAC:
                        meta.formatLabel = L"FLAC";
                        meta.bitsPerSample = mp4P->bitsPerSample();
                        break;
                    case TagLib::MP4::Properties::AAC:
                        meta.formatLabel = L"AAC";
                        break;
                    case TagLib::MP4::Properties::Opus:
                        meta.formatLabel = L"OPUS";
                        break;
                    case TagLib::MP4::Properties::AC3:
                        meta.formatLabel = L"AC3";
                        break;
                    case TagLib::MP4::Properties::EAC3:
                        meta.formatLabel = L"EAC3";
                        break;
                    case TagLib::MP4::Properties::DTS:
                        meta.formatLabel = L"DTS";
                        break;
                    default:
                        break;
                    }
                }
            }

            if (auto* file = ref.file()) {
                auto pictures = file->complexProperties("PICTURE");
                if (!pictures.isEmpty()) {
                    const TagLib::VariantMap* chosen = &pictures.front();
                    for (const auto& pic : pictures) {
                        auto it = pic.find("pictureType");
                        if (it != pic.end()) {
                            auto ptype = it->second.toString().upper();
                            if (ptype == "FRONT COVER" || ptype == "COVER (FRONT)") {
                                chosen = &pic;
                                break;
                            }
                        }
                    }

                    auto dataIt = chosen->find("data");
                    if (dataIt != chosen->end()) {
                        bool ok = false;
                        TagLib::ByteVector bv = dataIt->second.toByteVector(&ok);
                        if (ok && !bv.isEmpty()) {
                            meta.coverArt.assign(
                                reinterpret_cast<const uint8_t*>(bv.data()),
                                reinterpret_cast<const uint8_t*>(bv.data()) + bv.size());
                        }
                    }

                    auto mimeIt = chosen->find("mimeType");
                    if (mimeIt != chosen->end()) {
                        meta.coverMime = mimeIt->second.toString().toWString();
                    }
                }
            }
        }
    } catch (...) {
        // Fallback gracefully for raw streams TagLib doesn't parse
    }

    if (meta.title.empty()) {
        meta.title = filenameWithoutExtension(filePath);
    }

    return meta;
}


std::wstring buildQualityBadge(
    const std::wstring& formatLabel,
    int /*bitsPerSample*/,
    int sampleRateHz,
    int bitrateKbps) {
    std::wstring f = formatLabel;
    for (auto& ch : f) ch = static_cast<wchar_t>(towupper(ch));

    // Surround / Dolby formats
    if (f.find(L"ATMOS") != std::wstring::npos) return L"Dolby Atmos";
    if (f.find(L"AC3") != std::wstring::npos || f.find(L"EAC3") != std::wstring::npos ||
        f.find(L"E-AC-3") != std::wstring::npos || f.find(L"AC-3") != std::wstring::npos ||
        f.find(L"TRUEHD") != std::wstring::npos || f.find(L"DOLBY") != std::wstring::npos) {
        return L"Dolby";
    }
    if (f.find(L"DTS") != std::wstring::npos) return L"DTS";

    // Lossless codecs (Apple Music threshold: > 48 kHz = Hi-Res Lossless)
    if (f == L"FLAC" || f == L"ALAC" || f == L"WAV" || f == L"AIFF" || f == L"AIF" ||
        f == L"APE" || f == L"WV" || f == L"WAVPACK" || f == L"MLP" || f == L"PCM" ||
        f == L"MKA" || f == L"TAK" || f == L"TTA") {
        return (sampleRateHz > 48000) ? L"Hi-Res Lossless" : L"Lossless";
    }

    // Lossy codecs
    if (f == L"OPUS") {
        return (bitrateKbps >= 160) ? L"High Quality" : L"Standard";
    }
    if (bitrateKbps >= 256) return L"High Quality";
    return L"Standard";
}

} // namespace metadata
