// Win32 sample for the Windows desktop host. Run it for the interactive window, or
// StashNativeDesktopSample.exe -stash-auto <local|sizes|remote|secure> [-stash-url <url>] for a proof run.

#include "Sample.hpp"

#include <shobjidl.h>

#include <cstring>

static std::string argumentValue(int argc, char **argv, const char *name) {
    for (int i = 1; i + 1 < argc; i++) {
        if (std::strcmp(argv[i], name) == 0) {
            return argv[i + 1];
        }
    }
    return "";
}

int main(int argc, char **argv) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    // The sample's identity: Windows groups its windows by it, and getTelemetry() reports it as app.id.
    SetCurrentProcessExplicitAppUserModelID(sample::kSampleAppUserModelId);
    HINSTANCE instance = GetModuleHandleW(nullptr);
    HWND window = sample::createSampleWindow(instance);
    stash::StashNative::getInstance().prewarm();

    std::string mode = argumentValue(argc, argv, "-stash-auto");
    if (!mode.empty()) {
        bool hold = false;
        for (int i = 1; i < argc; i++) {
            hold = hold || std::strcmp(argv[i], "-stash-hold") == 0;
        }
        sample::startProof(mode, argumentValue(argc, argv, "-stash-url"), hold, window);
    }

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}
