// -stash-auto <local|sizes|remote|secure>: hands-free proof runs for CI and humans. Prints
// "STASH-PROOF <mode>: RESULT: PASS|FAIL" and exits with 0 / 1.
//
//   local   offline test page over the sample window, expects the full bridge round trip
//   sizes   offline card_states page: the card is resting, expands, and collapses back to the
//           resting size, measured through getTelemetry(). -stash-hold keeps each state on screen
//           for 4 s, for screenshots.
//   remote  -stash-url <https://...>: the page must load (navigation, pageLoaded)
//   secure  file:// without allowFileUrls and http:// are both refused with the checkout closed

#include "Sample.hpp"

#include <cstdio>
#include <cstdlib>

namespace sample {

namespace {

const UINT_PTR kProofTimeoutTimer = 77;
const UINT kProofTimeoutMs = 25000;

struct Proof {
    std::string mode;
    std::string remoteUrl;
    HWND host = nullptr;
    int phase = 0;
};

Proof g_proof;

void log(const std::string &line) {
    std::printf("STASH-PROOF %s: %s\n", g_proof.mode.c_str(), line.c_str());
    std::fflush(stdout);
}

std::string join(const std::vector<std::string> &items) {
    std::string out;
    for (size_t i = 0; i < items.size(); i++) {
        if (i > 0) {
            out += " -> ";
        }
        out += items[i];
    }
    return out;
}

void finish(bool pass, const std::string &detail) {
    log("RESULT: " + std::string(pass ? "PASS" : "FAIL") + " (" + detail + ")");
    log("events: " + join(EventLog::shared().types()));
    StashNativeDesktop_Shutdown();
    std::exit(pass ? 0 : 1);
}

void evaluateSecure(const std::vector<std::string> &types, bool presented) {
    size_t offset = static_cast<size_t>((g_proof.phase - 1) * 2);
    if (types.size() < offset + 2) {
        return;
    }
    bool passed = types[offset] == "navigationBlocked" && types[offset + 1] == "networkError" && !presented;
    if (!passed) {
        finish(false, "phase " + std::to_string(g_proof.phase) + " expected navigationBlocked -> networkError");
        return;
    }
    if (g_proof.phase == 1) {
        g_proof.phase = 2;
        log("phase 1 ok: file:// refused; opening http://example.com");
        stash::StashNative::getInstance().openCard("http://example.com/");
    } else {
        finish(true, "file:// and http:// refused, checkout never presented");
    }
}

// Adjacent navigation entries collapse into one (a redirect chain reports several); every other
// event stays, so duplicates cannot pass as the expected sequence.
std::vector<std::string> collapsedTypes() {
    std::vector<std::string> out;
    for (const std::string &type : EventLog::shared().types()) {
        if (type == "navigation" && !out.empty() && out.back() == "navigation") {
            continue;
        }
        out.push_back(type);
    }
    return out;
}

// A test page's own verdict (the named field), carried in the paymentSuccess payload.
std::string pageResult(const std::string &field) {
    std::string key = "\"" + field + "\":\"";
    for (const EventEntry &e : EventLog::shared().entries()) {
        if (e.type == "paymentSuccess") {
            size_t at = e.payload.find(key);
            if (at == std::string::npos) {
                return "no " + field + " result";
            }
            at += key.size();
            return e.payload.substr(at, e.payload.find('"', at) - at);
        }
    }
    return "no " + field + " result";
}

void evaluate() {
    std::vector<std::string> types = collapsedTypes();
    bool presented = stash::StashNative::getInstance().isCurrentlyPresented();
    if (g_proof.mode == "local") {
        // lock() reports nothing to the host; the page's own bridge checks ride on the result.
        std::vector<std::string> expected = {"navigation", "pageLoaded", "paymentSuccess"};
        if (types.size() >= expected.size()) {
            std::string bridge = pageResult("bridge");
            bool passed = std::vector<std::string>(types.begin(), types.begin() + static_cast<long>(expected.size())) == expected &&
                          !presented && bridge.compare(0, 2, "ok") == 0;
            finish(passed, passed ? "bridge round trip completed (" + bridge + "), checkout closed"
                                  : "unexpected sequence or bridge check: " + bridge);
        } else {
            for (const std::string &t : types) {
                if (t == "networkError") {
                    finish(false, "network error");
                }
            }
        }
    } else if (g_proof.mode == "sizes") {
        for (const std::string &t : types) {
            if (t == "paymentSuccess") {
                std::string sizes = pageResult("sizes");
                finish(sizes.compare(0, 2, "ok") == 0, "resting, expanded, collapsed: " + sizes);
            }
            if (t == "networkError") {
                finish(false, "network error");
            }
        }
    } else if (g_proof.mode == "remote") {
        for (const std::string &t : types) {
            if (t == "pageLoaded") {
                bool passed = !types.empty() && types[0] == "navigation" && presented;
                stash::StashNative::getInstance().dismiss();
                finish(passed, "checkout loaded");
            }
            if (t == "networkError") {
                finish(false, "network error");
            }
        }
    } else if (g_proof.mode == "secure") {
        evaluateSecure(types, presented);
    }
}

void CALLBACK onTimeout(HWND, UINT, UINT_PTR, DWORD) {
    finish(false, "timeout after " + std::to_string(kProofTimeoutMs / 1000) + "s");
}

}  // namespace

std::string testPageUrl(const char *name) {
    wchar_t module[MAX_PATH] = L"";
    DWORD length = GetModuleFileNameW(nullptr, module, MAX_PATH);
    std::string dir;
    if (length > 0 && length < MAX_PATH) {
        std::string exe = narrow(module);
        size_t slash = exe.find_last_of("\\/");
        std::string packaged = exe.substr(0, slash == std::string::npos ? 0 : slash) + "\\test-pages";
        if (GetFileAttributesW(widen(packaged).c_str()) != INVALID_FILE_ATTRIBUTES) {
            dir = packaged;
        }
    }
    if (dir.empty()) {
        dir = STASH_TEST_PAGES_DIR;
    }
    for (char &c : dir) {
        if (c == '\\') {
            c = '/';
        }
    }
    return "file:///" + dir + "/" + name;
}

void startProof(const std::string &mode, const std::string &remoteUrl, bool hold, HWND hostWindow) {
    g_proof.mode = mode;
    g_proof.remoteUrl = remoteUrl;
    g_proof.host = hostWindow;
    EventLog::shared().onEvent = [](const EventEntry &entry) {
        log("event " + entry.summary());
        evaluate();
    };
    SetTimer(hostWindow, kProofTimeoutTimer, kProofTimeoutMs, onTimeout);
    stash::StashNative &card = stash::StashNative::getInstance();
    if (mode == "local") {
        std::string url = testPageUrl("stash_validation_matrix.html") + "?auto=1";
        log("opening stash_validation_matrix.html?auto=1 with allowFileUrls");
        card.openCard(url, std::string("{\"allowFileUrls\":true}"));
    } else if (mode == "sizes") {
        std::string page = std::string("card_states.html") + (hold ? "?hold=1" : "");
        log("opening " + page + " with allowFileUrls");
        // A low resting height and the expanded card on all available height, so both states fit
        // and differ in any host window, a small test machine's included.
        card.openCard(testPageUrl("card_states.html") + (hold ? "?hold=1" : ""),
                      std::string("{\"preferredContentHeight\":360,\"maximumContentHeight\":0,\"allowFileUrls\":true}"));
    } else if (mode == "remote") {
        if (remoteUrl.empty()) {
            finish(false, "pass -stash-url <https://checkout url>");
        }
        // The generated link carries a signed token: name the origin only.
        log("opening " + urlOrigin(remoteUrl));
        card.openCard(remoteUrl);
    } else if (mode == "secure") {
        g_proof.phase = 1;
        std::string url = testPageUrl("stash_validation_matrix.html");
        log("opening stash_validation_matrix.html without allowFileUrls");
        card.openCard(url);
    } else {
        finish(false, "unknown mode, use local | sizes | remote | secure");
    }
}

}  // namespace sample
