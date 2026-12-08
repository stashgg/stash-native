// Native host of the shared sample screens and the checkout card.

#include "Sample.hpp"

#include <algorithm>

#include <windowsx.h>

#include <cstdio>
#include <cstdlib>
#include <string>

#include "StashDesktopJson.h"
#include "StashDesktopUrl.h"

namespace sample {

// -- Strings ---------------------------------------------------------------------------------

std::wstring widen(const std::string &utf8) {
    if (utf8.empty()) {
        return L"";
    }
    int len = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), nullptr, 0);
    std::wstring out(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), &out[0], len);
    return out;
}

std::string narrow(const std::wstring &utf16) {
    if (utf16.empty()) {
        return "";
    }
    int len = WideCharToMultiByte(CP_UTF8, 0, utf16.c_str(), static_cast<int>(utf16.size()), nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<size_t>(len), '\0');
    WideCharToMultiByte(CP_UTF8, 0, utf16.c_str(), static_cast<int>(utf16.size()), &out[0], len, nullptr, nullptr);
    return out;
}

// -- Event log -------------------------------------------------------------------------------

EventLog &EventLog::shared() {
    static EventLog instance;
    return instance;
}

static void STASH_NATIVE_DESKTOP_CALL onAbiEvent(const char *type, const char *payload, void *) {
    EventEntry entry = {type != nullptr ? type : "", payload != nullptr ? payload : ""};
    EventLog &log = EventLog::shared();
    log.entries_.push_back(entry);
    webUIEvent(entry);
    if (log.onEvent) {
        log.onEvent(entry);
    }
}

void EventLog::install() {
    StashNativeDesktop_SetEventCallback(onAbiEvent, nullptr);
}

std::string urlOrigin(const std::string &url) {
    return stash::desktop::url::origin(url);
}

std::string EventEntry::summary() const {
    if (type == "pageLoaded" || type == "webProcessCrashed") {
        return type + " " + payload;
    }
    if (type == "navigation") {
        return type + " " + urlOrigin(payload);
    }
    if (type == "navigationBlocked") {
        return type + " " + stash::desktop::json::getString(payload, "reason", "");
    }
    if (payload.empty()) {
        return type;
    }
    return type + " (" + std::to_string(payload.size()) + " bytes)";
}

std::vector<std::string> EventLog::types() const {
    std::vector<std::string> out;
    for (const EventEntry &e : entries_) {
        out.push_back(e.type);
    }
    return out;
}

// -- Window ----------------------------------------------------------------------------------

namespace {
LRESULT CALLBACK SampleWindowProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    if (webUIMessage(window, message, lparam)) return 0;
    switch (message) {
        case WM_SIZE: resizeWebUI(); return 0;
        case WM_DPICHANGED: {
            const auto *bounds = reinterpret_cast<RECT *>(lparam);
            SetWindowPos(window, nullptr, bounds->left, bounds->top, bounds->right - bounds->left,
                         bounds->bottom - bounds->top, SWP_NOZORDER | SWP_NOACTIVATE);
            return 0;
        }
        case WM_GETMINMAXINFO: {
            auto *limits = reinterpret_cast<MINMAXINFO *>(lparam);
            const double scale = GetDpiForWindow(window) / 96.0;
            limits->ptMinTrackSize = {static_cast<LONG>(500 * scale), static_cast<LONG>(460 * scale)};
            return 0;
        }
        case WM_CLOSE:
            stash::StashNative::getInstance().shutdown();
            destroyWebUI();
            DestroyWindow(window);
            return 0;
        case WM_DESTROY: PostQuitMessage(0); return 0;
        default: break;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}
}  // namespace

std::wstring sampleUIPath() {
    wchar_t executable[32768] = {};
    GetModuleFileNameW(nullptr, executable, static_cast<DWORD>(std::size(executable)));
    std::wstring path = executable;
    path = path.substr(0, path.find_last_of(L"\\/")) + L"\\sample-ui\\index.html";
    if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) return path;
    return widen(STASH_SAMPLE_UI_DIR) + L"/index.html";
}

HWND createSampleWindow(HINSTANCE instance) {
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = SampleWindowProc;
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_WINDOW);
    wc.lpszClassName = L"StashNativeDesktopSampleWindow";
    RegisterClassExW(&wc);
    RECT work = {};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    const double scale = GetDpiForSystem() / 96.0;
    const int width = std::min<int>(static_cast<int>(1000 * scale), work.right - work.left);
    const int height = std::min<int>(static_cast<int>(800 * scale), work.bottom - work.top);
    const auto title = L"Stash Native SDK " + widen(stash::StashNative::getVersion());
    HWND window = CreateWindowExW(0, wc.lpszClassName, title.c_str(), WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                                  work.left + (work.right - work.left - width) / 2,
                                  work.top + (work.bottom - work.top - height) / 2,
                                  width, height, nullptr, nullptr, instance, nullptr);
    if (!window) return nullptr;
    stash::StashNative::getInstance().setHostWindow(window);
    EventLog::shared().install();
    createWebUI(window);
    ShowWindow(window, SW_SHOW);
    UpdateWindow(window);
    return window;
}

}  // namespace sample
