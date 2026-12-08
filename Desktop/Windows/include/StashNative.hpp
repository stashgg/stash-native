// Typed C++ facade over the Stash Native desktop C ABI for native apps and custom engines on
// Windows, named like the Android SDK (StashNative.java): the StashNative singleton, its
// StashNativeListener and CardConfig, openCard / openBrowser, dismiss, resetPresentationState,
// isCurrentlyPresented, isPurchaseProcessing and getVersion, plus the desktop-only
// setHostWindow, prewarm and shutdown.
//
// Header-only on purpose: nothing STL-typed crosses the DLL boundary, so any MSVC version and
// either CRT can consume StashNativeDesktop.dll. Link the import library (StashNativeDesktop.lib)
// or define STASH_NATIVE_DESKTOP_NO_IMPORT and resolve the exports yourself.
//
// All calls must come from the thread that owns the host window's message loop; listener
// callbacks arrive on that thread after the WebView2 event that produced them has unwound.
#ifndef STASH_NATIVE_HPP
#define STASH_NATIVE_HPP

#include <charconv>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>

#include "StashNativeDesktop.h"

namespace stash {

// Threading and callback contract: every call goes on the thread that runs the host window's
// message loop (an STA; an MTA thread is refused with an error event). Listener callbacks are
// delivered on that same thread through a posted message, so they arrive after the WebView2
// event that produced them has unwound, never re-entrantly. target=_blank / window.open and
// openLink open the system browser and the checkout stays presented.
// Full guide: docs/architecture/desktop-windows.md in the stash-native repository.
class StashNative {
public:
    // The Android listener's callbacks. Each has an empty default, so override what you need.
    class StashNativeListener {
    public:
        virtual ~StashNativeListener() {}
        // order is the string from window.stash_sdk.onPaymentSuccess(order), empty when omitted.
        // With autoClose on, the card closes before this is called.
        virtual void onPaymentSuccess(const std::string &order) { (void)order; }
        virtual void onPaymentFailure() {}
        // The player closed the card (Esc, a click on the backdrop, the standalone window's close
        // button), the page called window.close(), dismiss() ran, or the host window closed.
        virtual void onCardDismissed() {}
        virtual void onPageLoaded(long long loadTimeMs) { (void)loadTimeMs; }
        // Checkout ended on a network error; the card is closed and onCardDismissed is not called.
        virtual void onNetworkError() {}
        // The page called externalBrowser(url): by default the checkout closed without
        // onCardDismissed and the themed URL opened in the system browser. With keepOpen the card
        // stays open and this is informational. Desktop does not report the browser closing.
        virtual void onExternalPayment(const std::string &url) { (void)url; }
    };

    // The mobile card's fields and defaults. Sizes are DIPs of web content; available space wins
    // over them. Copied and normalized when the card opens: a value that is not a finite positive
    // number (finite and non-negative for the maximum and the margin) takes its default.
    struct CardConfig {
        float preferredContentWidth = 400;
        // The resting height.
        float preferredContentHeight = 560;
        // The expanded height (the page's expand()); 0 uses all available height.
        float maximumContentHeight = 720;
        float edgeMargin = 16;
        // Allows the player to close the card (Esc, a click on the backdrop). Page close, payment
        // callbacks and dismiss() are independent of it.
        bool allowDismiss = true;
        bool autoClose = true;
        // Desktop only: Attached draws the card over the host window; Window opens its own window.
        enum class Presentation { Attached, Window };
        Presentation presentation = Presentation::Attached;
    };

    static StashNative &getInstance() {
        static StashNative instance;
        return instance;
    }

    // The SDK version string, for example "3.1.0". Matches the iOS and Android getVersion().
    static const char *getVersion() { return StashNativeDesktop_GetVersion(); }

    // Edge DevTools on the checkout webviews. Debug / QA builds only.
    static void setInspectableWebViewsEnabled(bool enabled) {
        StashNativeDesktop_SetInspectableWebViewsEnabled(enabled ? 1 : 0);
    }

    // The listener outlives the presentation; pass nullptr to clear. Replaces any C callback
    // set directly through StashNativeDesktop_SetEventCallback.
    void setListener(StashNativeListener *listener) {
        listener_ = listener;
        StashNativeDesktop_SetEventCallback(listener != nullptr ? &StashNative::trampoline : nullptr, this);
    }

    // Desktop only: the HWND the card is shown over. Optional: without it the active window of
    // this process is used.
    void setHostWindow(void *hwnd) { StashNativeDesktop_SetHostWindow(hwnd); }

    void openCard(const std::string &url, const CardConfig *config = nullptr);

    // For engine wrappers: the config as the C ABI's JSON (keys in StashNativeDesktop.h).
    void openCard(const std::string &url, const std::string &configJson) {
        StashNativeDesktop_OpenCard(url.c_str(), configJson.c_str());
    }

    // System browser. There is no browser-closed callback on desktop.
    void openBrowser(const std::string &url) { StashNativeDesktop_OpenBrowser(url.c_str()); }

    // Closes the checkout and calls onCardDismissed; works while the page's lock holds the card.
    void dismiss() { StashNativeDesktop_Dismiss(); }

    // Closes the checkout without callbacks.
    void resetPresentationState() { StashNativeDesktop_ResetPresentationState(); }

    bool isCurrentlyPresented() const { return StashNativeDesktop_IsCurrentlyPresented() != 0; }
    // True while the page holds the card with lock(): the player cannot close it.
    bool isPurchaseProcessing() const { return StashNativeDesktop_IsPurchaseProcessing() != 0; }

    // Desktop only: creates the browser processes ahead of time so the first checkout opens instantly.
    void prewarm() { StashNativeDesktop_Prewarm(); }

    // Desktop only: releases the WebView2 environment and clears the C callback and with it this
    // listener. Call at exit. To use the SDK again afterwards, call setListener again before the
    // next open: nothing is re-attached implicitly.
    void shutdown() {
        StashNativeDesktop_Shutdown();
        listener_ = nullptr;
    }

private:
    StashNative() : listener_(nullptr) {}
    StashNative(const StashNative &) = delete;
    StashNative &operator=(const StashNative &) = delete;

    static void STASH_NATIVE_DESKTOP_CALL trampoline(const char *type, const char *payload, void *userData);

    StashNativeListener *listener_;
};

namespace detail {

// std::to_chars is locale-independent by definition (printf honours LC_NUMERIC, and the parser
// reads JSON, not the process locale); the float overload gives the shortest round-trip form.
inline std::string number(float v) {
    char buf[32];
    std::to_chars_result r = std::to_chars(buf, buf + sizeof(buf), v);
    return r.ec == std::errc() ? std::string(buf, r.ptr) : std::string("0");
}

inline void appendField(std::string &json, const char *key, const std::string &valueText) {
    json += json.size() > 1 ? ",\"" : "\"";
    json += key;
    json += "\":";
    json += valueText;
}

inline void appendBool(std::string &json, const char *key, bool v) {
    appendField(json, key, v ? "true" : "false");
}

// A size that is not finite is left out (JSON has no NaN or infinity), so the default applies;
// every finite value is sent and the SDK normalizes it.
inline void appendSize(std::string &json, const char *key, float v) {
    if (std::isfinite(v)) {
        appendField(json, key, number(v));
    }
}

inline std::string cardConfigJson(const StashNative::CardConfig &c) {
    std::string json = "{";
    appendSize(json, STASH_NATIVE_DESKTOP_CONFIG_PREFERRED_CONTENT_WIDTH, c.preferredContentWidth);
    appendSize(json, STASH_NATIVE_DESKTOP_CONFIG_PREFERRED_CONTENT_HEIGHT, c.preferredContentHeight);
    appendSize(json, STASH_NATIVE_DESKTOP_CONFIG_MAXIMUM_CONTENT_HEIGHT, c.maximumContentHeight);
    appendSize(json, STASH_NATIVE_DESKTOP_CONFIG_EDGE_MARGIN, c.edgeMargin);
    appendBool(json, STASH_NATIVE_DESKTOP_CONFIG_ALLOW_DISMISS, c.allowDismiss);
    appendBool(json, STASH_NATIVE_DESKTOP_CONFIG_AUTO_CLOSE, c.autoClose);
    appendField(json, STASH_NATIVE_DESKTOP_CONFIG_PRESENTATION,
                c.presentation == StashNative::CardConfig::Presentation::Window ? "\"window\"" : "\"attached\"");
    json += "}";
    return json;
}

// Maps an ABI event onto the listener. Diagnostics (navigation, navigationBlocked,
// webProcessCrashed, error) have no listener method.
inline void dispatchEvent(StashNative::StashNativeListener *listener, const char *type, const char *payload) {
    if (listener == nullptr || type == nullptr) {
        return;
    }
    std::string value = payload != nullptr ? payload : "";
    if (std::strcmp(type, STASH_NATIVE_DESKTOP_EVENT_PAYMENT_SUCCESS) == 0) {
        listener->onPaymentSuccess(value);
    } else if (std::strcmp(type, STASH_NATIVE_DESKTOP_EVENT_PAYMENT_FAILURE) == 0) {
        listener->onPaymentFailure();
    } else if (std::strcmp(type, STASH_NATIVE_DESKTOP_EVENT_CARD_DISMISSED) == 0) {
        listener->onCardDismissed();
    } else if (std::strcmp(type, STASH_NATIVE_DESKTOP_EVENT_PAGE_LOADED) == 0) {
        listener->onPageLoaded(std::strtoll(value.c_str(), nullptr, 10));
    } else if (std::strcmp(type, STASH_NATIVE_DESKTOP_EVENT_NETWORK_ERROR) == 0) {
        listener->onNetworkError();
    } else if (std::strcmp(type, STASH_NATIVE_DESKTOP_EVENT_EXTERNAL_PAYMENT) == 0) {
        listener->onExternalPayment(value);
    }
}

}  // namespace detail

inline void StashNative::openCard(const std::string &url, const CardConfig *config) {
    std::string json = config != nullptr ? detail::cardConfigJson(*config) : "{}";
    StashNativeDesktop_OpenCard(url.c_str(), json.c_str());
}

inline void STASH_NATIVE_DESKTOP_CALL StashNative::trampoline(const char *type, const char *payload, void *userData) {
    StashNative *self = static_cast<StashNative *>(userData);
    if (self != nullptr) {
        detail::dispatchEvent(self->listener_, type, payload);
    }
}

}  // namespace stash

#endif
