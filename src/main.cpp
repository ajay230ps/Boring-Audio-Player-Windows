#include <windows.h>
#include <shellapi.h>

#include <winrt/base.h>

#include <string>

#include "registry.h"
#include "window.h"

namespace {
constexpr const wchar_t* kSingleInstanceMutex = L"Local\\BoringAudioPlayer_SingleInstance_v1";

bool forwardToExistingInstance(const std::wstring& filePath) {
    HWND existing = FindWindowW(PopupWindow::kWindowClass, nullptr);
    if (!existing) return false;

    COPYDATASTRUCT cds{};
    cds.dwData = PopupWindow::kCopyDataOpenFile;
    cds.cbData = static_cast<DWORD>((filePath.size() + 1) * sizeof(wchar_t));
    cds.lpData = const_cast<wchar_t*>(filePath.c_str());

    DWORD_PTR result = 0;
    SendMessageTimeoutW(existing, WM_COPYDATA, 0, reinterpret_cast<LPARAM>(&cds),
                        SMTO_ABORTIFHUNG, 3000, &result);
    return true;
}
} // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int) {
    winrt::init_apartment(winrt::apartment_type::single_threaded);

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);

    std::wstring arg1;
    if (argv && argc >= 2) {
        arg1 = argv[1];
    }
    if (argv) {
        LocalFree(argv);
    }

    if (arg1 == L"--register") {
        std::wstring msg;
        bool ok = registry::registerOpenWith(msg);
        MessageBoxW(nullptr, msg.c_str(), L"Boring Audio Player", ok ? MB_ICONINFORMATION : MB_ICONWARNING);
        return ok ? 0 : 1;
    }
    if (arg1 == L"--unregister") {
        std::wstring msg;
        registry::unregisterOpenWith(msg);
        MessageBoxW(nullptr, msg.c_str(), L"Boring Audio Player", MB_ICONINFORMATION);
        return 0;
    }

    if (arg1.empty()) {
        if (!PopupWindow::promptForAudioFile(nullptr, arg1)) {
            return 0;
        }
    }

    HANDLE mutex = CreateMutexW(nullptr, FALSE, kSingleInstanceMutex);
    if (mutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        if (forwardToExistingInstance(arg1)) {
            CloseHandle(mutex);
            return 0;
        }
    }

    PopupWindow window;
    int exitCode = 1;
    if (window.create(hInstance, arg1)) {
        exitCode = window.runMessageLoop();
    }

    if (mutex) {
        CloseHandle(mutex);
    }
    return exitCode;
}
