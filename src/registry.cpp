#include "registry.h"

#include <windows.h>
#include <objbase.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <wrl/client.h>

#include <filesystem>
#include <vector>

namespace fs = std::filesystem;
using Microsoft::WRL::ComPtr;

namespace registry {

static const wchar_t* kAppSubKey = L"Software\\Classes\\Applications\\BoringAudioPlayer.exe";
static const wchar_t* kProgId = L"BoringAudioPlayer.AudioFile";
static const wchar_t* kProgIdSubKey = L"Software\\Classes\\BoringAudioPlayer.AudioFile";

static const std::vector<const wchar_t*> kAudioExtensions = {
    L".flac", L".alac", L".m4a",  L".mp3",  L".opus", L".ogg",  L".oga",
    L".wav",  L".wma",  L".aac",  L".mka",  L".ac3",  L".eac3", L".dts",
    L".ape",  L".wv",   L".aiff", L".aif",  L".mp2",  L".mpc",  L".tta",
    L".dsf",  L".dff",  L".webm", L".caf",  L".amr",  L".spx",  L".m4b",
    L".m3u",  L".m3u8"
};

static bool setRegString(HKEY root, const std::wstring& subKey, const wchar_t* valueName, const std::wstring& data) {
    HKEY key = nullptr;
    LONG res = RegCreateKeyExW(root, subKey.c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr);
    if (res != ERROR_SUCCESS) return false;

    DWORD bytes = static_cast<DWORD>((data.size() + 1) * sizeof(wchar_t));
    res = RegSetValueExW(key, valueName, 0, REG_SZ, reinterpret_cast<const BYTE*>(data.c_str()), bytes);
    RegCloseKey(key);
    return res == ERROR_SUCCESS;
}

static fs::path getStartMenuShortcutPath() {
    PWSTR programsDir = nullptr;
    fs::path result;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Programs, 0, nullptr, &programsDir)) && programsDir) {
        result = fs::path(programsDir) / L"Boring Audio Player.lnk";
        CoTaskMemFree(programsDir);
    }
    return result;
}

static void createStartMenuShortcut(const std::wstring& exePath) {
    fs::path lnkPath = getStartMenuShortcutPath();
    if (lnkPath.empty()) return;

    ComPtr<IShellLinkW> link;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&link)))) {
        return;
    }
    link->SetPath(exePath.c_str());
    link->SetDescription(L"Boring Audio Player");
    link->SetIconLocation(exePath.c_str(), 0);

    ComPtr<IPersistFile> pf;
    if (SUCCEEDED(link.As(&pf))) {
        pf->Save(lnkPath.c_str(), TRUE);
    }
}

static void removeStartMenuShortcut() {
    fs::path lnkPath = getStartMenuShortcutPath();
    if (!lnkPath.empty()) {
        std::error_code ec;
        fs::remove(lnkPath, ec);
    }
}

bool registerOpenWith(std::wstring& outMessage) {
    wchar_t exeBuf[MAX_PATH] = {};
    if (GetModuleFileNameW(nullptr, exeBuf, MAX_PATH) == 0) {
        outMessage = L"Could not determine executable path.";
        return false;
    }
    std::wstring exePath(exeBuf);
    std::wstring openCmd = L"\"" + exePath + L"\" \"%1\"";
    std::wstring iconVal = L"\"" + exePath + L"\",0";

    bool ok = true;
    ok &= setRegString(HKEY_CURRENT_USER, kAppSubKey, L"FriendlyAppName", L"Boring Audio Player");
    ok &= setRegString(HKEY_CURRENT_USER, std::wstring(kAppSubKey) + L"\\DefaultIcon", nullptr, iconVal);
    ok &= setRegString(HKEY_CURRENT_USER, std::wstring(kAppSubKey) + L"\\shell\\open", nullptr, L"Play with Boring Audio Player");
    ok &= setRegString(HKEY_CURRENT_USER, std::wstring(kAppSubKey) + L"\\shell\\open\\command", nullptr, openCmd);

    ok &= setRegString(HKEY_CURRENT_USER, kProgIdSubKey, nullptr, L"Boring Audio Player Audio File");
    ok &= setRegString(HKEY_CURRENT_USER, std::wstring(kProgIdSubKey) + L"\\DefaultIcon", nullptr, iconVal);
    ok &= setRegString(HKEY_CURRENT_USER, std::wstring(kProgIdSubKey) + L"\\shell\\open\\command", nullptr, openCmd);

    std::wstring supportedKey = std::wstring(kAppSubKey) + L"\\SupportedTypes";
    for (const wchar_t* ext : kAudioExtensions) {
        ok &= setRegString(HKEY_CURRENT_USER, supportedKey, ext, L"");
        std::wstring openWithProgIds = std::wstring(L"Software\\Classes\\") + ext + L"\\OpenWithProgids";
        ok &= setRegString(HKEY_CURRENT_USER, openWithProgIds, kProgId, L"");
    }

    createStartMenuShortcut(exePath);
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);

    if (ok) {
        outMessage =
            L"Boring Audio Player is now registered in Windows 11's 'Open with' menu!\n\n"
            L"Right-click any audio file -> Open with -> Boring Audio Player.\n"
            L"To remove it anytime, run Unregister_OpenWith.bat.";
    } else {
        outMessage = L"Registration completed with some registry warnings.";
    }
    return ok;
}

bool unregisterOpenWith(std::wstring& outMessage) {
    RegDeleteTreeW(HKEY_CURRENT_USER, kAppSubKey);
    RegDeleteTreeW(HKEY_CURRENT_USER, kProgIdSubKey);

    for (const wchar_t* ext : kAudioExtensions) {
        std::wstring openWithProgIds = std::wstring(L"Software\\Classes\\") + ext + L"\\OpenWithProgids";
        HKEY key = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, openWithProgIds.c_str(), 0, KEY_SET_VALUE, &key) == ERROR_SUCCESS) {
            RegDeleteValueW(key, kProgId);
            RegCloseKey(key);
        }
    }

    removeStartMenuShortcut();
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);

    outMessage = L"Boring Audio Player has been cleanly removed from Windows 'Open with' and Start Menu.";
    return true;
}

} // namespace registry
