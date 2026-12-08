---
title: macOS desktop
parent: Package Architecture
nav_exclude: true
description: How the macOS desktop host works. In development, not released yet.
---

# macOS Implementation

## What The macOS Host Does

The macOS host wraps web checkout in `WKWebView`, presents it as a card over the game's own window (the game keeps rendering underneath), and exposes the same `window.stash_sdk` bridge as mobile. Native apps use the Objective-C `StashNative` facade with `StashNativeDelegate`, named like the iOS SDK; game engines bind the C ABI in [`Desktop/include/StashNativeDesktop.h`](https://github.com/stashgg/stash-native/blob/main/Desktop/include/StashNativeDesktop.h). Both drive one core.

Minimum platform: macOS 11 (see [`Desktop/Package.swift`](https://github.com/stashgg/stash-native/blob/main/Desktop/Package.swift)). Universal arm64 + x86_64.

## Source Files

Paths relative to repository root.

| Role | File |
|------|------|
| Public facade, delegate protocol, config types | [`Desktop/macOS/Sources/StashNativeDesktop/include/StashNative.h`](https://github.com/stashgg/stash-native/blob/main/Desktop/macOS/Sources/StashNativeDesktop/include/StashNative.h) |
| C ABI header of record (both OSes) | [`Desktop/include/StashNativeDesktop.h`](https://github.com/stashgg/stash-native/blob/main/Desktop/include/StashNativeDesktop.h) |
| Version | [`Desktop/include/StashNativeDesktopVersion.h`](https://github.com/stashgg/stash-native/blob/main/Desktop/include/StashNativeDesktopVersion.h) |
| Facade over the core, delegate mapping | [`Desktop/macOS/Sources/StashNativeDesktop/StashNative.mm`](https://github.com/stashgg/stash-native/blob/main/Desktop/macOS/Sources/StashNativeDesktop/StashNative.mm) |
| Core: session lifetime, webview factory, prewarm, event dispatch | [`Desktop/macOS/Sources/StashNativeDesktop/StashDesktopCore.mm`](https://github.com/stashgg/stash-native/blob/main/Desktop/macOS/Sources/StashNativeDesktop/StashDesktopCore.mm) |
| AppKit surface: backdrop, card, spinner, standalone window | [`Desktop/macOS/Sources/StashNativeDesktop/StashNativeCardPresenter.mm`](https://github.com/stashgg/stash-native/blob/main/Desktop/macOS/Sources/StashNativeDesktop/StashNativeCardPresenter.mm) |
| `WKNavigationDelegate` / `WKUIDelegate`, timers, crash recovery, message proxy | [`Desktop/macOS/Sources/StashNativeDesktop/StashNativeCardWebViewDelegates.mm`](https://github.com/stashgg/stash-native/blob/main/Desktop/macOS/Sources/StashNativeDesktop/StashNativeCardWebViewDelegates.mm) |
| C ABI exports | [`Desktop/macOS/Sources/StashNativeDesktop/StashNativeDesktopExports.mm`](https://github.com/stashgg/stash-native/blob/main/Desktop/macOS/Sources/StashNativeDesktop/StashNativeDesktopExports.mm) |
| Config objects and conversion to the shared config | [`Desktop/macOS/Sources/StashNativeDesktop/StashNativeConfigs.mm`](https://github.com/stashgg/stash-native/blob/main/Desktop/macOS/Sources/StashNativeDesktop/StashNativeConfigs.mm) |
| Private declarations | [`Desktop/macOS/Sources/StashNativeDesktop/StashNativeCardPrivate.h`](https://github.com/stashgg/stash-native/blob/main/Desktop/macOS/Sources/StashNativeDesktop/StashNativeCardPrivate.h) |
| Shared contract (script, URL, theme, config, session) | [`Desktop/shared/`](https://github.com/stashgg/stash-native/blob/main/Desktop/shared/) |
| Bundle build | [`Desktop/macOS/build_bundle.sh`](https://github.com/stashgg/stash-native/blob/main/Desktop/macOS/build_bundle.sh) |
| SwiftPM package (shared target, host, sample, tests) | [`Desktop/Package.swift`](https://github.com/stashgg/stash-native/blob/main/Desktop/Package.swift) |

Sample app (Swift, delegate and C ABI wiring): [`Desktop/macOS/Sample/StashNativeDesktopSample/`](https://github.com/stashgg/stash-native/blob/main/Desktop/macOS/Sample/StashNativeDesktopSample/). It starts on the Howling Woods test instance with the mobile samples' values, signs with the base64-decoded ingress secret as they do, and carries [`Info.plist`](https://github.com/stashgg/stash-native/blob/main/Desktop/macOS/Sample/Info.plist) (`com.stash.native.desktop`, the SDK version) in its executable, so a plain SwiftPM executable reports a bundle identifier.

## Public API Surface

Declared in [`StashNative.h`](https://github.com/stashgg/stash-native/blob/main/Desktop/macOS/Sources/StashNativeDesktop/include/StashNative.h), named like the iOS SDK's `StashNative.h`:

- `StashNative`: `+sharedInstance`, `+getVersion`, `+setInspectableWebViewsEnabled:`, `delegate`, `isCurrentlyPresented`, `isPurchaseProcessing`, `-openCardWithURL:config:`, `-openBrowserWithURL:`, `-dismiss`, `-resetPresentationState`. Desktop only: `hostWindow` (optional; the key window, then the main window), `-openCardWithURL:configJSON:` (the wrapper JSON), `-prewarm`, `-shutdown`.
- `StashNativeCardConfig`: the iOS fields and defaults, `preferredContentWidth` 400, `preferredContentHeight` 560 (the resting height), `maximumContentHeight` 720 (the expanded height, 0 for all available), `edgeMargin` 16, `allowDismiss`, `autoClose`. Desktop only: `presentation` (`StashNativePresentationAttached` or `Window`). Copied and normalized when the card opens, as on iOS.
- `StashNativeDelegate`: `stashNativeDidCompletePaymentWithOrder:`, `stashNativeDidFailPayment`, `stashNativeDidDismissCard`, `stashNativeDidLoadPage:`, `stashNativeDidEncounterNetworkError`, `stashNativeDidRequestExternalPaymentWithURL:`. There is no browser-closed callback on desktop.

C ABI: see [Windows Implementation](desktop-windows.md#c-abi) for the export list; it is identical here. Every call is marshalled to the main queue, except that the state reads are atomic and `SetEventCallback` and `Shutdown` change the callback on the calling thread (see State Model And Safety).

## Injection And Bridge Model

The script is [`Desktop/shared/StashSdkScript.h`](https://github.com/stashgg/stash-native/blob/main/Desktop/shared/StashSdkScript.h) with the WebKit prelude (`window.webkit.messageHandlers[name].postMessage`), installed as a `WKUserScript` at document start, main frame only. One `StashDesktopMessageProxy` is registered for every handler name on every webview the core creates (the prewarmed one included), takes messages from the main frame of the live webview only, and routes them to the current session. `getTelemetry()` uses a reply handler (`WKScriptMessageHandlerWithReply`) that answers with the session's snapshot.

| JS entry ([`docs/stash-sdk-js.md`](../stash-sdk-js.md)) | Handler name (`STASH_SDK_MSG_*`) |
|----------|------|
| `onPaymentSuccess` | `stashPaymentSuccess` |
| `onPaymentFailure` | `stashPaymentFailure` |
| `lock` (alias `onPurchaseProcessing`) | `stashPurchaseProcessing` |
| `unlock` (alias `onProcessingCompleted`) | `stashProcessingCompleted` |
| `expand`, `collapse` | `stashExpand`, `stashCollapse` |
| `externalBrowser` (alias `openExternalBrowser`) | `stashExternalPayment`, with `{url, keepOpen}` |
| `openLink` | `stashOpenLink` |
| `triggerHaptic` | `stashTriggerHaptic` (nothing to play on desktop) |
| `getTelemetry` | `stashTelemetry` (reply handler) |
| `window.close` | `stashWindowClose` |

Dispatch is `Session::handleMessage` in [`StashDesktopSession.cpp`](https://github.com/stashgg/stash-native/blob/main/Desktop/shared/StashDesktopSession.cpp), shared with Windows.

## Runtime Architecture

```mermaid
flowchart TB
    App[HostApp or Engine]
    Facade[StashNative / C ABI]
    Core[StashDesktopCore]
    Session[Session shared]
    Presenter[StashNativeCardPresenter]
    Web[WKWebView]

    App --> Facade --> Core
    Core --> Session
    Core --> Presenter --> Web
    Web -->|messages, navigation| Session
    Session -->|events| Core --> App
```

The core owns one `Session` per presentation; the session keeps living until the next open so the WebKit callback that closes it can finish. Events are dispatched asynchronously on the main queue (the iOS delegate discipline) to the C callback and the delegate.

## Presentation

- Attached (default): `StashBackdropView` (40% black, a click asks the session to dismiss) over the host window's content view, and `StashCardView` centred on it with 14 pt continuous corners. The card is the web content with rounded corners, with no native header: the page draws its own close control. A spinner shows until the first load, Esc goes through a local event monitor, and the card relays out on host resize.
- Size: `resolveCardGeometry` in [`StashDesktopConfig.cpp`](https://github.com/stashgg/stash-native/blob/main/Desktop/shared/StashDesktopConfig.cpp), shared with Windows. Available space is the host's content size minus `edgeMargin` on each side (never below 200 x 240 pt). The card is `preferredContentWidth` wide within it; the resting height is `preferredContentHeight`, the expanded height `maximumContentHeight` (all available when 0), both within it, so available space wins over every value.
- `expand()` and `collapse()` from the page animate the card between the two heights (0.25 s, no animation with Reduce Motion), keeping the same webview, document and form state. The selected height survives host resizes.
- Window (`StashNativePresentationWindow`, or `presentation: "window"` in the JSON): a titled `NSWindow` sized like the card within the screen's visible frame, for an app without a host window. Expanding resizes the window around its centre. Its close button goes through the session like any other player dismissal.
- Browser: `NSWorkspace openURL:` with the theme parameter appended.
- Keyboard focus: the card takes it when it opens and gives it back when it closes, to the responder that had it in the host window (the edited text field, not the window's field editor), else the host's content view. After the standalone window, the window that was key before it becomes key again.

`allowDismiss = false`: the backdrop and Esc are refused, and the standalone window has no close button; `window.close()` from the page and `-dismiss` still close it. While the page holds `lock()`, the player cannot close the card either way.

## Loading, Timeout, Retry, And Error Semantics

`StashNativeCardLoadDelegate`, one per presentation:

- Stall reload after `kStallRetrySeconds` (1.25 s) up to `kMaxStallReloads` (2), not armed for `file://` checkouts; hard deadline `kNetworkDeadlineSeconds` (15 s). Constants in [`StashDesktopConfig.h`](https://github.com/stashgg/stash-native/blob/main/Desktop/shared/StashDesktopConfig.h).
- Main-frame HTTP status >= 400 before the first finished page (the first document or anything it navigates to on its own): `networkError`; after a finished page an HTTP error document is shown like any page. Redirect statuses keep the timers armed; any other response marks the initial load complete. `file:` / `data:` commits do the same. A main-frame response WebKit would download (an unshowable type or `Content-Disposition: attachment`) or hand to a plugin is refused: `networkError` before the first finished page, the shown page stays afterwards; a download WebKit starts on its own (error 102) is classified the same way.
- `pageLoaded(ms)` on the first finished main-frame navigation of the presentation.
- Load failures, before or after the first finished page (a body that fails while still arriving included): `networkError`, as on mobile 3.x. After a web-content process death the reload counts as a first load again. `NSURLErrorCancelled` is ignored.
- Web-content process death: `webProcessCrashed` with `reloading` before the one reload, `terminal` before the `networkError` on a second death.
- JavaScript `alert` / `confirm` / `prompt` run as sheets on the presenting window; dismiss, reset, shutdown and the host window closing end an open sheet as cancelled. Esc dismisses only from the presenting window and never while a sheet is attached to it.
- The attached host window closing ends the session with `cardDismissed`, so a later open is not refused as already presented.
- A main-frame navigation blocked by policy (`http://`, `file://` without `allowFileUrls`) before the first load: `navigationBlocked` then `networkError`; afterwards the loaded page stays.
- Sub-frames follow the same scheme policy (`http://` never, `file://` only with `allowFileUrls`): a refused frame reports `navigationBlocked` and the parent page stays, before or after the first load.

## Theming And Appearance

`systemPrefersDark` reads `NSApp.effectiveAppearance`, which decides the `theme=` parameter, the card colour and whether the dark-card script from [`StashSdkScript.h`](https://github.com/stashgg/stash-native/blob/main/Desktop/shared/StashSdkScript.h) is injected at document start and end (pins `html`/`body` background and `color-scheme`).

## State Model And Safety

- Double presentation: a second open while the surface is live is ignored with a log; a presented flag with nothing on screen is cleared and the open proceeds (iOS self-heal).
- Session id: delegates capture it and drop callbacks from earlier presentations.
- `closeSurface` releases the load delegate and webview on the next run-loop turn: both are often mid-callback when a session closes.
- `shutdown` resets, drops the prewarmed webview and clears the C callback. `StashNativeDesktop_SetEventCallback` and `StashNativeDesktop_Shutdown` are barriers that do not wait for the main thread: the callback is guarded by a lock that delivery holds while it runs, so they take effect on the calling thread and return once no call to the old callback is in flight, and it is never called again (a managed domain may unload right after). A main thread that waits for the caller can no longer deadlock them. `Shutdown` releases the webviews on the main queue afterwards. The bundle is never unloaded by the engines.

## Building And Testing

- `cd Desktop && swift build && swift test`
- `Desktop/macOS/build_bundle.sh` produces `Desktop/macOS/build/StashNativeDesktop.bundle` and fails if any ABI export is missing. `STASH_SIGN_IDENTITY` signs it; the release archive is unsigned. A shipping app must re-sign the nested bundle with its own certificate before signing and notarizing the outer app: Gatekeeper validates nested code and hardened-runtime library validation rejects a bundle from another Team ID (see COMPATIBILITY.md).
- `cd Desktop && swift run StashNativeDesktopSample -stash-auto local` is the WKWebView smoke test: the validation page checks the bridge and reports through a payment success. `sizes` checks resting, expanded and collapsed sizes through `getTelemetry()` (`-stash-hold` keeps each state on screen for screenshots), `secure` the navigation policy, `remote -stash-url <url>` a real checkout.
- Static analysis: `clang++ --analyze` over every `.mm` and `.cpp`. CI runs all of it in [`desktop.yml`](https://github.com/stashgg/stash-native/blob/main/.github/workflows/desktop.yml).

## Maintenance Notes

Any change to handler names or `window.stash_sdk` functions must update [`Desktop/shared/StashSdkScript.h`](https://github.com/stashgg/stash-native/blob/main/Desktop/shared/StashSdkScript.h), the mobile scripts, [`docs/stash-sdk-js.md`](../stash-sdk-js.md) and the shared tests. Presentation and load semantics that exist on both desktop OSes belong in the shared `Session`, not in this host.
