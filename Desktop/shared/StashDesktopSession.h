// One checkout presentation, from open to teardown, as a pure state machine. Both desktop hosts
// drive it: the bridge's messages, navigation decisions and user dismiss requests come in, host
// events and surface commands go out through SessionHost. This is where the callback contract
// shared with the mobile SDKs lives (once-guards, which paths emit cardDismissed, the page's
// lock, resting and expanded height, external-browser handoff, the telemetry snapshot), so the
// two OS cores cannot drift from each other.
#ifndef STASH_DESKTOP_SESSION_H
#define STASH_DESKTOP_SESSION_H

#include <cstdint>
#include <string>

#include "StashDesktopConfig.h"

namespace stash {
namespace desktop {

// Hosts deliver events after the call that produced them has returned (macOS: dispatch_async
// on the main queue, Windows: a posted message). The session relies on that: terminal
// sequences are queued in full before an integrator callback can run, so a checkout opened from
// inside a callback never receives the previous session's events.
class SessionHost {
public:
    virtual ~SessionHost() {}
    // Deliver an event to the wrapper / facade. Called synchronously; the host may queue.
    virtual void emitEvent(const std::string &type, const std::string &payload) = 0;
    // Tear the webview UI down (may be deferred, e.g. posted on Windows). Never emits.
    virtual void closeSurface() = 0;
    // http / https in the system browser.
    virtual void openSystemBrowser(const std::string &url) = 0;
    // Non-web scheme handed to the OS; failures are silent.
    virtual void openDeeplinkExternally(const std::string &url) = 0;
    // The page selected the expanded (true) or resting (false) card height.
    virtual void applyExpanded(bool expanded) { (void)expanded; }
    // Unix time in milliseconds, for the telemetry timestamps.
    virtual int64_t nowUnixMs() const;
    virtual void log(const std::string &message) { (void)message; }
};

// What a host knows about the machine, the app and the card for getTelemetry(). Empty strings and
// negative numbers are unknown and become null; the session adds the SDK version, the card state
// and the timing.
struct TelemetryFacts {
    std::string platform;        // "macos" or "windows"
    std::string manufacturer;
    std::string model;
    int64_t memoryBytes = -1;
    std::string osVersion;
    std::string appId;
    std::string appVersion;
    std::string appBuild;
    std::string webViewEngine;   // "webkit" or "webview2"
    std::string webViewVersion;
    double windowWidth = -1, windowHeight = -1;  // the host window, in points / DIPs
    double cardWidth = -1, cardHeight = -1;
    int lowPowerMode = -1;       // -1 unknown, 0 or 1
    std::string thermalState;    // nominal, fair, serious, critical
};

enum class NavigationDecision { Load, Cancel };

class Session {
public:
    Session(SessionHost &host, const SurfaceConfig &config, bool systemPrefersDark);

    const SurfaceConfig &config() const { return config_; }
    bool themeIsDark() const { return dark_; }
    std::string themedUrl(const std::string &url) const;

    // Presented until a terminal path runs (auto-close result, dismiss, network error, external
    // payment, reset). Finished sessions ignore every further input.
    bool isPresented() const { return presented_; }
    bool isFinished() const { return finished_; }
    // The page's lock(): user dismissal and window.close() are refused while it holds.
    bool isPurchaseProcessing() const { return purchaseProcessing_; }
    bool isExpanded() const { return expanded_; }
    bool pageLoadedEmitted() const { return pageLoadedEmitted_; }

    // Bridge messages by STASH_SDK_MSG_* name; payload is the coerced string / JSON text.
    // STASH_SDK_MSG_TELEMETRY needs a reply, so hosts answer it with telemetryJson() instead.
    void handleMessage(const std::string &name, const std::string &payload);

    void handlePaymentSuccess(const std::string &order);
    void handlePaymentFailure();
    void handleLock();
    void handleUnlock();
    void handleExpand(bool expanded);
    void handleWindowClose();
    // {"url": ..., "keepOpen": bool} from externalBrowser(), or a bare URL string.
    void handleExternalPayment(const std::string &payload);
    void handleOpenLink(const std::string &rawUrl);

    // getTelemetry(): the mobile 3.x schema as JSON text, in the mobile key order, with null for
    // what desktop cannot provide. The first call is recorded as timing.firstCallAt.
    std::string telemetryJson(const TelemetryFacts &facts);

    // Main-frame policy: deeplinks are consumed (stash-pay results run the bridge flows, other
    // schemes go to the OS silently), file:// needs allowFileUrls, http is blocked, everything
    // else loads and reports a navigation event. A block before the first finished load is a
    // networkError (nothing to show); a block afterwards leaves the loaded page in place.
    NavigationDecision decideMainFrameNavigation(const std::string &url);
    // Sub-frames: deeplinks are consumed the same way and the scheme policy is identical (file://
    // needs allowFileUrls, http is blocked); a refused frame reports navigationBlocked and leaves
    // the parent page in place.
    NavigationDecision decideSubFrameNavigation(const std::string &url);
    // target=_blank / window.open: web URLs open the external browser and the checkout stays;
    // any other scheme is handed to the OS unchanged; empty / about:blank dropped.
    void handleNewWindow(const std::string &url);

    // First finished main-frame load of the presentation: pageLoaded once, spinner hides.
    void handlePageFinished(double loadTimeMs);
    // Load failure / deadline / repeated web-process crash: closes without cardDismissed.
    void handleNetworkError();

    // Backdrop click, Esc, the standalone window's close button. False when refused (the page's lock,
    // processing, or allowDismiss = false).
    bool requestUserDismiss();
    // StashNativeDesktop_Dismiss: closes and emits cardDismissed.
    void dismiss();
    // StashNativeDesktop_ResetPresentationState: closes with no events.
    void reset();

private:
    void runDeeplinkResult(const std::string &url);
    void finishWithoutDismissEvent();
    void finishWithDismissEvent();
    bool resultOnceGuard();

    SessionHost &host_;
    SurfaceConfig config_;
    bool dark_;
    bool presented_ = true;
    bool finished_ = false;
    bool purchaseProcessing_ = false;
    bool expanded_ = false;
    bool paymentResultHandled_ = false;
    bool dismissEmitted_ = false;
    bool pageLoadedEmitted_ = false;
    int64_t openedAt_ = 0;
    int64_t pageLoadedAt_ = -1;
    double pageLoadTimeMs_ = -1;
    int64_t firstTelemetryCallAt_ = -1;
};

}  // namespace desktop
}  // namespace stash

#endif
