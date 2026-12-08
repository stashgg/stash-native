// Windows-side checks: web message parsing, the per-game user data folder, the header-only
// facade (config serialization and listener dispatch) and the ABI version through the DLL.
// The shared contract vectors run in Desktop/shared/tests on every platform.
#include <windows.h>

#include <clocale>
#include <cmath>
#include <cstdio>
#include <limits>
#include <string>

#include "StashDesktopConfig.h"
#include "StashDesktopJson.h"
#include "StashDesktopWebMessage.hpp"
#include "StashNative.hpp"

static int g_failures = 0;
static int g_checks = 0;

#define CHECK(cond)                                                                       \
    do {                                                                                  \
        g_checks++;                                                                       \
        if (!(cond)) {                                                                    \
            g_failures++;                                                                 \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                   \
        }                                                                                 \
    } while (0)

using namespace stash::desktop::win;

static void testWebMessageParsing() {
    std::string type;
    std::string payload;
    CHECK(parseWebMessage("{\"type\":\"stashPaymentSuccess\",\"data\":\"order-1\"}", type, payload));
    CHECK(type == "stashPaymentSuccess" && payload == "order-1");
    CHECK(parseWebMessage("{\"type\":\"stashPaymentFailure\",\"data\":{\"reason\":\"declined\"}}", type, payload));
    CHECK(type == "stashPaymentFailure" && payload == "{\"reason\":\"declined\"}");
    CHECK(parseWebMessage("{\"type\":\"stashOptin\"}", type, payload));
    CHECK(type == "stashOptin" && payload.empty());
    CHECK(parseWebMessage("{\"type\":\"stashPaymentSuccess\",\"data\":null}", type, payload));
    CHECK(payload.empty());
    // Pre-stringified message: one level of quoting is unwrapped.
    CHECK(parseWebMessage("\"{\\\"type\\\":\\\"stashWindowClose\\\",\\\"data\\\":{}}\"", type, payload));
    CHECK(type == "stashWindowClose" && payload == "{}");
    CHECK(!parseWebMessage("{\"data\":1}", type, payload));
    CHECK(!parseWebMessage("\"just a string\"", type, payload));
    CHECK(!parseWebMessage("", type, payload));
    CHECK(!parseWebMessage("[1,2]", type, payload));
}

static bool hasShape(const std::wstring &folder, const std::wstring &prefix) {
    // <prefix>-<8 hex>\WebView2
    const std::wstring tail = L"\\WebView2";
    if (folder.size() != prefix.size() + 9 + tail.size() || folder.compare(0, prefix.size(), prefix) != 0 ||
        folder[prefix.size()] != L'-' || folder.compare(folder.size() - tail.size(), tail.size(), tail) != 0) {
        return false;
    }
    for (size_t i = prefix.size() + 1; i < prefix.size() + 9; i++) {
        wchar_t c = folder[i];
        if (!((c >= L'0' && c <= L'9') || (c >= L'a' && c <= L'f'))) {
            return false;
        }
    }
    return true;
}

// getTelemetry()'s answer: the snapshot as a JSON string, keyed to the page's request id.
static void testTelemetryReply() {
    using stash::desktop::win::telemetryReplyMessage;
    std::string snapshot = "{\"schemaVersion\":1}";
    std::string reply = telemetryReplyMessage("7", &snapshot);
    CHECK(reply == "{\"type\":\"stashTelemetryReply\",\"id\":7,\"json\":\"{\\\"schemaVersion\\\":1}\"}");
    CHECK(stash::desktop::json::isObject(reply));
    CHECK(stash::desktop::json::getString(reply, "json", "") == snapshot);
    // No snapshot: null, so the page's promise rejects.
    CHECK(telemetryReplyMessage("8", nullptr) == "{\"type\":\"stashTelemetryReply\",\"id\":8,\"json\":null}");
    // The id comes from the page: anything but a plain integer becomes 0.
    CHECK(telemetryReplyMessage("1,\"x\":2", nullptr).find("\"id\":0,") != std::string::npos);
    CHECK(telemetryReplyMessage("", nullptr).find("\"id\":0,") != std::string::npos);
}

static void testUserDataFolder() {
    std::wstring alpha = userDataFolderFor(L"C:\\Users\\me\\AppData\\Local", L"C:\\Games\\Alpha\\Game.exe");
    std::wstring beta = userDataFolderFor(L"C:\\Users\\me\\AppData\\Local", L"D:\\Games\\Beta\\Game.exe");
    CHECK(hasShape(alpha, L"C:\\Users\\me\\AppData\\Local\\Stash\\game"));
    CHECK(hasShape(beta, L"C:\\Users\\me\\AppData\\Local\\Stash\\game"));
    // Same basename, different installs: different profiles.
    CHECK(alpha != beta);
    // Stable for one install, whatever the path's case or separators, non-ASCII included.
    CHECK(userDataFolderFor(L"C:\\Users\\me\\AppData\\Local", L"c:/games/alpha/game.exe") == alpha);
    CHECK(userDataFolderFor(L"C:\\Users\\me\\AppData\\Local", L"C:\\Games\\\u00C4Game.exe") ==
          userDataFolderFor(L"C:\\Users\\me\\AppData\\Local", L"c:/games/\u00E4game.exe"));
    CHECK(hasShape(userDataFolderFor(L"C:\\Users\\me\\AppData\\Local", L"C:\\Games\\\u00C4Game.exe"),
                   L"C:\\Users\\me\\AppData\\Local\\Stash\\\u00E4game"));
    CHECK(hasShape(userDataFolderFor(L"C:\\Users\\me\\AppData\\Local\\", L"MyGame.exe"),
                   L"C:\\Users\\me\\AppData\\Local\\Stash\\mygame"));
    CHECK(hasShape(userDataFolderFor(L"", L""), L".\\Stash\\game"));
}

struct RecordingListener : stash::StashNative::StashNativeListener {
    std::string last;
    long long loadTime = 0;
    void onPaymentSuccess(const std::string &order) override { last = "success:" + order; }
    void onPaymentFailure() override { last = "failure"; }
    void onCardDismissed() override { last = "dismissed"; }
    void onPageLoaded(long long ms) override { last = "loaded"; loadTime = ms; }
    void onNetworkError() override { last = "network"; }
    void onExternalPayment(const std::string &url) override { last = "external:" + url; }
};

static void testFacade() {
    using CardConfig = stash::StashNative::CardConfig;
    // The mobile defaults, and the same defaults after a round trip through the JSON.
    CardConfig defaults;
    std::string json = stash::detail::cardConfigJson(defaults);
    stash::desktop::SurfaceConfig parsed = stash::desktop::parseSurfaceConfig(json);
    CHECK(stash::desktop::json::isObject(json));
    CHECK(parsed.preferredContentWidth == 400 && parsed.preferredContentHeight == 560);
    CHECK(parsed.maximumContentHeight == 720 && parsed.edgeMargin == 16);
    CHECK(parsed.allowDismiss && parsed.autoClose);
    CHECK(parsed.presentation == stash::desktop::Presentation::Attached);

    CardConfig typed;
    typed.preferredContentWidth = 480;
    typed.preferredContentHeight = 600.5f;
    typed.maximumContentHeight = 0;
    typed.allowDismiss = false;
    typed.autoClose = false;
    typed.presentation = CardConfig::Presentation::Window;
    std::string typedJson = stash::detail::cardConfigJson(typed);
    CHECK(typedJson.find("\"preferredContentWidth\":480") != std::string::npos);
    CHECK(typedJson.find("\"preferredContentHeight\":600.5") != std::string::npos);
    CHECK(typedJson.find("\"maximumContentHeight\":0") != std::string::npos);
    CHECK(typedJson.find("\"presentation\":\"window\"") != std::string::npos);
    stash::desktop::SurfaceConfig typedParsed = stash::desktop::parseSurfaceConfig(typedJson);
    CHECK(typedParsed.preferredContentWidth == 480 && typedParsed.maximumContentHeight == 0);
    CHECK(!typedParsed.allowDismiss && !typedParsed.autoClose);
    CHECK(typedParsed.presentation == stash::desktop::Presentation::Window);

    // Non-finite sizes are left out of the JSON, and invalid finite ones are normalized by the SDK:
    // either way the default applies, and the object stays well formed.
    CardConfig bad;
    bad.preferredContentWidth = std::numeric_limits<float>::quiet_NaN();
    bad.preferredContentHeight = std::numeric_limits<float>::infinity();
    bad.maximumContentHeight = -1;
    bad.edgeMargin = -5;
    std::string badJson = stash::detail::cardConfigJson(bad);
    CHECK(stash::desktop::json::isObject(badJson));
    CHECK(badJson.find("\"preferredContentWidth\"") == std::string::npos);
    stash::desktop::SurfaceConfig badParsed = stash::desktop::parseSurfaceConfig(badJson);
    CHECK(badParsed.preferredContentWidth == 400 && badParsed.preferredContentHeight == 560);
    CHECK(badParsed.maximumContentHeight == 720 && badParsed.edgeMargin == 16);

    // Serialization ignores a decimal-comma process locale.
    if (std::setlocale(LC_NUMERIC, "de-DE") != nullptr) {
        CardConfig fractional;
        fractional.preferredContentWidth = 640.5f;
        std::string localized = stash::detail::cardConfigJson(fractional);
        CHECK(localized.find("\"preferredContentWidth\":640.5") != std::string::npos);
        CHECK(stash::desktop::json::isObject(localized));
        std::setlocale(LC_NUMERIC, "C");
    }

    RecordingListener listener;
    stash::detail::dispatchEvent(&listener, STASH_NATIVE_DESKTOP_EVENT_PAYMENT_SUCCESS, "o1");
    CHECK(listener.last == "success:o1");
    stash::detail::dispatchEvent(&listener, STASH_NATIVE_DESKTOP_EVENT_PAGE_LOADED, "123");
    CHECK(listener.last == "loaded" && listener.loadTime == 123);
    stash::detail::dispatchEvent(&listener, STASH_NATIVE_DESKTOP_EVENT_CARD_DISMISSED, "");
    CHECK(listener.last == "dismissed");
    stash::detail::dispatchEvent(&listener, STASH_NATIVE_DESKTOP_EVENT_EXTERNAL_PAYMENT, "https://x/?theme=dark");
    CHECK(listener.last == "external:https://x/?theme=dark");
    stash::detail::dispatchEvent(&listener, STASH_NATIVE_DESKTOP_EVENT_NAVIGATION, "https://x/");
    CHECK(listener.last == "external:https://x/?theme=dark");
    stash::detail::dispatchEvent(&listener, STASH_NATIVE_DESKTOP_EVENT_PAYMENT_FAILURE, nullptr);
    CHECK(listener.last == "failure");
    stash::detail::dispatchEvent(nullptr, STASH_NATIVE_DESKTOP_EVENT_PAYMENT_FAILURE, "");
}

static void testAbiThroughDll() {
    std::string version = stash::StashNative::getVersion();
    CHECK(version == STASH_NATIVE_DESKTOP_VERSION);
    stash::StashNative &card = stash::StashNative::getInstance();
    CHECK(!card.isCurrentlyPresented());
    CHECK(!card.isPurchaseProcessing());
    // Safe without a presentation and without a message loop.
    card.dismiss();
    card.resetPresentationState();
    card.openCard("");
    CHECK(!card.isCurrentlyPresented());
    stash::StashNative::setInspectableWebViewsEnabled(true);
    stash::StashNative::setInspectableWebViewsEnabled(false);
}

static bool gStandaloneExpanded = false;

static void STASH_NATIVE_DESKTOP_CALL standaloneEvent(const char *type, const char *, void *) {
    if (std::string(type) == STASH_NATIVE_DESKTOP_EVENT_PAYMENT_SUCCESS) {
        gStandaloneExpanded = true;
    }
}

static void testStandaloneFitsWorkArea() {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    StashNativeDesktop_SetEventCallback(standaloneEvent, nullptr);
    StashNativeDesktop_OpenCard(
        "data:text/html,<script>window.addEventListener('load',function(){window.stash_sdk.expand();"
        "setTimeout(function(){window.stash_sdk.onPaymentSuccess({});},700);});</script>",
        "{\"presentation\":\"window\",\"edgeMargin\":0,\"maximumContentHeight\":0,\"autoClose\":false}");
    const ULONGLONG deadline = GetTickCount64() + 15000;
    while (!gStandaloneExpanded && GetTickCount64() < deadline) {
        MSG message;
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        Sleep(10);
    }
    CHECK(gStandaloneExpanded);
    HWND window = FindWindowW(L"StashNativeDesktopStandalone", nullptr);
    CHECK(window != nullptr);
    if (window) {
        RECT frame = {}, client = {};
        GetWindowRect(window, &frame);
        GetClientRect(window, &client);
        MONITORINFO info = {};
        info.cbSize = sizeof(info);
        CHECK(GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &info));
        CHECK(frame.left >= info.rcWork.left && frame.top >= info.rcWork.top);
        CHECK(frame.right <= info.rcWork.right && frame.bottom <= info.rcWork.bottom);
        CHECK(std::abs((client.right - client.left) * 96.0 / GetDpiForWindow(window) - 400.0) < 1);
    }
    StashNativeDesktop_Shutdown();
}

static void testCardRestoresGameControlFocus() {
    HWND host = CreateWindowExW(0, L"STATIC", L"Stash focus regression", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                0, 0, 500, 400, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    CHECK(host != nullptr);
    HWND field = CreateWindowExW(0, L"EDIT", L"Game input", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                                 20, 20, 150, 30, host, nullptr, GetModuleHandleW(nullptr), nullptr);
    CHECK(field != nullptr);
    SetForegroundWindow(host);
    SetFocus(field);
    CHECK(GetFocus() == field);
    StashNativeDesktop_SetHostWindow(host);
    // Without a compatibility manifest, x64 uses the standalone fallback; ARM64 can attach.
    StashNativeDesktop_OpenCard("data:text/html,<p>checkout</p>", "{}");
    CHECK(StashNativeDesktop_IsCurrentlyPresented());
    std::printf("focus presentation: %s\n", FindWindowW(L"StashNativeDesktopStandalone", nullptr) ? "standalone" : "attached");
    StashNativeDesktop_Dismiss();
    CHECK(GetForegroundWindow() == host);
    CHECK(GetFocus() == field);
    StashNativeDesktop_Shutdown();
    StashNativeDesktop_SetHostWindow(nullptr);
    DestroyWindow(host);
}

int main(int argc, char **argv) {
    if (argc > 1 && std::string(argv[1]) == "--standalone-proof") {
        testStandaloneFitsWorkArea();
        testCardRestoresGameControlFocus();
        std::printf("%d checks, %d failures\n", g_checks, g_failures);
        return g_failures == 0 ? 0 : 1;
    }
    testWebMessageParsing();
    testTelemetryReply();
    testUserDataFolder();
    testFacade();
    testAbiThroughDll();
    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
