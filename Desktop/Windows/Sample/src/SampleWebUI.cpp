#include "Sample.hpp"

#include <objbase.h>
#include <WebView2.h>
#include <shlwapi.h>
#include <shlobj.h>
#include <iterator>
#include <wrl.h>

#include <atomic>
#include <cstdio>
#include <memory>
#include <mutex>
#include <thread>

#include "StashDesktopJson.h"

namespace sample {
namespace {
using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;
namespace json = stash::desktop::json;
constexpr UINT kGenerated = WM_APP + 73;

struct Generated {
    uint64_t generation;
    int id;
    std::string url;
    std::string error;
};

struct UI {
    HWND window = nullptr;
    std::mutex mutex;
    uint64_t generation = 0;
    ComPtr<ICoreWebView2Controller> controller;
    ComPtr<ICoreWebView2> webview;
    std::wstring url;
    std::shared_ptr<std::atomic<int>> requests = std::make_shared<std::atomic<int>>(0);
};
std::shared_ptr<UI> current;

void send(const std::shared_ptr<UI> &ui, const std::string &message) {
    if (!ui->webview) return;
    const auto script = widen("window.stashSampleReceive(" + message + ")");
    ui->webview->ExecuteScript(script.c_str(), nullptr);
}

void uiError(const std::shared_ptr<UI> &ui, const std::string &message) {
    if (!ui->webview) {
        MessageBoxW(ui->window, widen(message).c_str(), L"Stash Native SDK", MB_OK | MB_ICONERROR);
        return;
    }
    send(ui, "{\"type\":\"error\",\"message\":" + json::quote(message) + "}");
}

bool trustedSource(ICoreWebView2 *view, const std::wstring &expected) {
    LPWSTR source = nullptr;
    if (FAILED(view->get_Source(&source)) || !source) return false;
    const bool trusted = _wcsicmp(source, expected.c_str()) == 0;
    CoTaskMemFree(source);
    return trusted;
}

void runUIProof(const std::shared_ptr<UI> &ui) {
    const wchar_t *script = L"window.stashSampleProof()";
    ui->webview->ExecuteScript(script, Callback<ICoreWebView2ExecuteScriptCompletedHandler>(
        [](HRESULT status, LPCWSTR result) -> HRESULT {
            const bool pass = SUCCEEDED(status) && result && wcscmp(result, L"true") == 0;
            std::printf("STASH-UI: RESULT: %s\n", pass ? "PASS" : "FAIL");
            std::fflush(stdout);
            ExitProcess(pass ? 0 : 1);
        }).Get());
}

void generate(const std::shared_ptr<UI> &ui, const std::string &body) {
    const int id = static_cast<int>(json::getNumber(body, "id", 0));
    Settings settings;
    settings.appId = json::getString(body, "appId", "");
    settings.ingressSecret = json::getString(body, "ingressSecret", "");
    settings.environment = json::getBool(body, "production", false) ? Environment::Production : Environment::Test;
    const auto payload = json::getString(body, "payload", "");
    const bool webshop = json::getBool(body, "webshop", false);
    if (id <= 0 || payload.size() > 1024 * 1024 || settings.appId.empty() || settings.ingressSecret.empty()) {
        uiError(ui, "App ID, ingress secret and a valid request payload are required.");
        return;
    }
    auto count = ui->requests;
    if (count->fetch_add(1) >= 2) {
        count->fetch_sub(1);
        send(ui, "{\"type\":\"generated\",\"id\":" + std::to_string(id) +
                 ",\"error\":\"Previous requests are finishing. Try again shortly.\"}");
        return;
    }
    uint64_t generation;
    {
        std::lock_guard<std::mutex> lock(ui->mutex);
        generation = ++ui->generation;
    }
    std::weak_ptr<UI> weak = ui;
    std::thread([weak, count, generation, id, settings, payload, webshop] {
        auto result = std::make_unique<Generated>();
        result->generation = generation;
        result->id = id;
        generateCheckoutUrl(settings, payload, result->url, result->error, webshop);
        count->fetch_sub(1);
        if (auto state = weak.lock()) {
            std::lock_guard<std::mutex> lock(state->mutex);
            if (state->window && state->generation == generation &&
                PostMessageW(state->window, kGenerated, 0, reinterpret_cast<LPARAM>(result.get()))) result.release();
        }
    }).detach();
}

void command(const std::shared_ptr<UI> &ui, const std::string &body) {
    if (body.size() > 2 * 1024 * 1024 || !json::isObject(body)) return;
    const auto action = json::getString(body, "action", "");
    auto &sdk = stash::StashNative::getInstance();
    if (action == "ready") {
        std::string stored;
        const bool loaded = loadSampleState(stored);
        send(ui, "{\"type\":\"boot\",\"platform\":\"windows\",\"version\":" + json::quote(stash::StashNative::getVersion()) +
                 ",\"appId\":" + json::quote(kDefaultAppId) + ",\"ingressSecret\":" + json::quote(kDefaultIngressSecret) +
                 ",\"state\":" + json::quote(stored) + ",\"storageError\":" + (loaded ? "false" : "true") + "}");
    } else if (action == "ui-ready") {
        const auto &tab = initialTab();
        if (tab == "test" || tab == "shop" || tab == "settings" || tab == "instances") {
            const auto script = widen("document.querySelector('[data-tab=" + tab + "]').click()");
            ui->webview->ExecuteScript(script.c_str(), nullptr);
        }
        if (uiProofRequested()) runUIProof(ui);
    } else if (action == "generate") {
        generate(ui, body);
    } else if (action == "cancel") {
        std::lock_guard<std::mutex> lock(ui->mutex);
        ++ui->generation;
    } else if (action == "save") {
        const auto text = json::getString(body, "state", "");
        if (json::isObject(text) && !saveSampleState(text)) send(ui, "{\"type\":\"storage-error\"}");
    } else if (action == "inspect") {
        stash::StashNative::setInspectableWebViewsEnabled(json::getBool(body, "enabled", false));
    } else if (action == "open") {
        const auto url = json::getString(body, "url", "");
        if (url.compare(0, 8, "https://") != 0) { uiError(ui, "Enter a valid HTTPS checkout URL."); return; }
        if (json::getString(body, "mode", "") == "browser") sdk.openBrowser(url);
        else sdk.openCard(url, json::getString(body, "config", "{}"));
    } else if (action == "hosted") {
        sdk.openCard("https://test.stashpreview.com/", json::getString(body, "config", "{}"));
    } else if (action == "matrix") {
        auto config = json::getString(body, "config", "{}");
        if (!json::isObject(config)) config = "{}";
        config.pop_back();
        config += config.size() > 1 ? ",\"allowFileUrls\":true}" : "\"allowFileUrls\":true}";
        sdk.openCard(testPageUrl("stash_validation_matrix.html") + "?auto=1", config);
    } else if (action == "dismiss") sdk.dismiss();
    else if (action == "reset") sdk.resetPresentationState();
    else if (action == "clear") EventLog::shared().clear();
    else if (action == "copy") {
        const auto text = widen(json::getString(body, "text", ""));
        const auto bytes = (text.size() + 1) * sizeof(wchar_t);
        HGLOBAL data = GlobalAlloc(GMEM_MOVEABLE, bytes);
        if (!data) return;
        void *buffer = GlobalLock(data);
        if (!buffer) { GlobalFree(data); return; }
        memcpy(buffer, text.c_str(), bytes);
        GlobalUnlock(data);
        if (OpenClipboard(ui->window)) {
            EmptyClipboard();
            if (!SetClipboardData(CF_UNICODETEXT, data)) GlobalFree(data);
            CloseClipboard();
        } else GlobalFree(data);
    }
}
}  // namespace

void createWebUI(HWND window) {
    current = std::make_shared<UI>();
    current->window = window;
    const std::wstring path = sampleUIPath();
    wchar_t url[32768] = {};
    DWORD length = static_cast<DWORD>(std::size(url));
    if (FAILED(UrlCreateFromPathW(path.c_str(), url, &length, 0))) { uiError(current, "Sample UI not found."); return; }
    current->url = url;
    wchar_t local[MAX_PATH] = {};
    SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, local);
    const std::wstring profile = std::wstring(local) + L"\\Stash\\NativeSample\\WebView2";
    std::weak_ptr<UI> weak = current;
    const HRESULT status = CreateCoreWebView2EnvironmentWithOptions(nullptr, profile.c_str(), nullptr,
        Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
            [weak](HRESULT result, ICoreWebView2Environment *environment) -> HRESULT {
                auto ui = weak.lock();
                if (!ui || !ui->window) return S_OK;
                if (FAILED(result) || !environment) { uiError(ui, "Install the WebView2 Runtime to run this sample."); return S_OK; }
                return environment->CreateCoreWebView2Controller(ui->window,
                    Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                        [weak](HRESULT controllerResult, ICoreWebView2Controller *controller) -> HRESULT {
                            auto state = weak.lock();
                            if (!state || !state->window) return S_OK;
                            if (FAILED(controllerResult) || !controller) return S_OK;
                            state->controller = controller;
                            controller->get_CoreWebView2(&state->webview);
                            RECT bounds; GetClientRect(state->window, &bounds); controller->put_Bounds(bounds);
                            ComPtr<ICoreWebView2Settings> settings;
                            state->webview->get_Settings(&settings);
                            if (settings) { settings->put_AreDefaultContextMenusEnabled(FALSE); settings->put_AreDevToolsEnabled(FALSE); }
                            EventRegistrationToken token;
                            state->webview->add_NavigationStarting(Callback<ICoreWebView2NavigationStartingEventHandler>(
                                [weak](ICoreWebView2 *, ICoreWebView2NavigationStartingEventArgs *args) -> HRESULT {
                                    auto view = weak.lock(); LPWSTR uri = nullptr; args->get_Uri(&uri);
                                    if (!view || !uri || _wcsicmp(uri, view->url.c_str()) != 0) args->put_Cancel(TRUE);
                                    CoTaskMemFree(uri); return S_OK;
                                }).Get(), &token);
                            state->webview->add_NewWindowRequested(Callback<ICoreWebView2NewWindowRequestedEventHandler>(
                                [](ICoreWebView2 *, ICoreWebView2NewWindowRequestedEventArgs *args) -> HRESULT {
                                    args->put_Handled(TRUE); return S_OK;
                                }).Get(), &token);
                            state->webview->add_WebMessageReceived(Callback<ICoreWebView2WebMessageReceivedEventHandler>(
                                [weak](ICoreWebView2 *sender, ICoreWebView2WebMessageReceivedEventArgs *args) -> HRESULT {
                                    auto view = weak.lock();
                                    if (!view || !trustedSource(sender, view->url)) return S_OK;
                                    LPWSTR text = nullptr;
                                    if (SUCCEEDED(args->get_WebMessageAsJson(&text)) && text) command(view, narrow(text));
                                    CoTaskMemFree(text); return S_OK;
                                }).Get(), &token);
                            return state->webview->Navigate(state->url.c_str());
                        }).Get());
            }).Get());
    if (FAILED(status)) MessageBoxW(window, L"Install the Microsoft Edge WebView2 Runtime to run this sample.", L"Stash Native SDK", MB_OK | MB_ICONERROR);
}

bool webUIMessage(HWND window, UINT message, LPARAM value) {
    if (message != kGenerated) return false;
    std::unique_ptr<Generated> result(reinterpret_cast<Generated *>(value));
    if (current && current->window == window && result->generation == current->generation) {
        send(current, "{\"type\":\"generated\",\"id\":" + std::to_string(result->id) + ",\"url\":" +
                      json::quote(result->url) + ",\"error\":" + json::quote(result->error) + "}");
    }
    return true;
}

void resizeWebUI() {
    if (current && current->controller) { RECT rect; GetClientRect(current->window, &rect); current->controller->put_Bounds(rect); }
}

void destroyWebUI() {
    if (!current) return;
    const HWND window = current->window;
    { std::lock_guard<std::mutex> lock(current->mutex); current->window = nullptr; ++current->generation; }
    if (current->controller) current->controller->Close();
    current->webview.Reset(); current->controller.Reset();
    MSG message;
    while (PeekMessageW(&message, window, kGenerated, kGenerated, PM_REMOVE)) delete reinterpret_cast<Generated *>(message.lParam);
    current.reset();
}

void webUIEvent(const EventEntry &entry) {
    if (current) send(current, "{\"type\":\"event\",\"event\":" + json::quote(entry.type) +
                             ",\"summary\":" + json::quote(entry.summary()) + ",\"presented\":" +
                             (stash::StashNative::getInstance().isCurrentlyPresented() ? "true" : "false") + "}");
}

}  // namespace sample
