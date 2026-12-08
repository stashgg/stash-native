---
title: Desktop Checkout
nav_order: 7
description: Show Stash Pay checkout in a WebKit or WebView2 card over a desktop game.
---

# Desktop Checkout

Desktop checkout shows the same Stash Pay page in a card over your game window. macOS uses AppKit and WKWebView; Windows uses Win32 and WebView2. The page uses the [same `window.stash_sdk` calls](../stash-sdk-js.md) as mobile, including payment results, expand, collapse, lock, and telemetry.

Desktop packages join [GitHub Releases](https://github.com/stashgg/stash-native/releases) starting with 3.2.0. Unity and Unreal desktop bindings require a separate integration; their current mobile packages do not load these libraries.

## Install

| Platform | Requirement | Archive |
|---|---|---|
| macOS | macOS 11 or later, Apple silicon or Intel | `StashNativeDesktop-macos-universal-<tag>.zip` |
| Windows | Windows 10 version 1809 or later, WebView2 Evergreen Runtime | `StashNativeDesktop-windows-x64-<tag>.zip` or `StashNativeDesktop-windows-arm64-<tag>.zip` |

Choose the Windows archive for your game's process architecture. The x64 DLL runs in an x64 process, including under Windows on Arm emulation. The ARM64 DLL runs in a native ARM64 process. The WebView2 loader and C runtime are linked into the DLL; the WebView2 Runtime must be installed separately.

Libraries are unsigned. On macOS, sign the bundle with your game's signing identity and include it in your game's notarization. Windows publishers can sign the DLL as part of their game distribution.

### Windows C++

Copy `StashNativeDesktop.dll` beside your executable, link `StashNativeDesktop.lib`, and add the archive's `include` directory to your compiler's include paths. Call the SDK on your window's message-loop thread. Your executable's manifest must declare Windows 10 compatibility for the attached card's layered child windows; otherwise the SDK falls back to a standalone window.

```cpp
#include "StashNative.hpp"

stash::StashNative &sdk = stash::StashNative::getInstance();
sdk.setHostWindow(gameWindow); // HWND
sdk.openCard(checkoutUrl);
```

Implement `stash::StashNative::StashNativeListener` and pass it to `setListener()` to receive results. Keep the listener alive until you clear it. Generate checkout links and verify payments on your backend before granting items.

### macOS and engine bindings

Load `StashNativeDesktop.bundle` with `dlopen` and resolve the functions declared in `include/StashNativeDesktop.h` with `dlsym`. The bundle is a Mach-O loadable library, rather than a framework directory. Keep it loaded for the process lifetime; call `StashNativeDesktop_Shutdown()` before an engine domain reload or game exit.

The C ABI is the same on macOS and Windows. Set a callback with `StashNativeDesktop_SetEventCallback`, pass your `NSWindow *` or `HWND` to `StashNativeDesktop_SetHostWindow`, and open checkout with `StashNativeDesktop_OpenCard(url, configJson)`. Strings are UTF-8. Copy callback strings before returning; the SDK owns their storage. On macOS, operations are queued to the main thread and callbacks run there. Clearing the C callback takes effect before the call returns, including from another thread.

For an AppKit source integration, build `Desktop/Package.swift` and use the `StashNative` facade in `Desktop/macOS/Sources/StashNativeDesktop/include/StashNative.h`. The repository-root Swift package contains the iOS modules.

## Card behavior

The card attaches to your host window by default. Without a usable host window, or with `"presentation":"window"`, it opens in a standalone window. Set the host explicitly in a game or editor with several windows.

Configuration uses the mobile names and defaults: `preferredContentWidth` 400, `preferredContentHeight` 560, `maximumContentHeight` 720, `edgeMargin` 16, `allowDismiss` true, and `autoClose` true. Dimensions are points on macOS and DIPs on Windows. Available space limits the card; a maximum height of zero uses all available height. Expand and collapse resize the live webview and preserve its document and form state.

Esc, a click outside the attached card, or the standalone close button requests dismissal. `allowDismiss:false` disables user dismissal. The page's `lock()` prevents user dismissal and `window.close()` until it calls `unlock()` or reports a payment result. Host calls to dismiss or reset remain available.

Desktop has these platform differences:

- `externalBrowser()` and `openLink()` use the system browser. Desktop cannot report when that browser closes. With `{keepOpen:true}`, the checkout card stays open for the player's return.
- `triggerHaptic()` has no effect. Telemetry uses `null` for mobile-only facts such as keyboard, orientation, safe areas, and folding.
- Orientation preferences have no effect. QR Code Linking is a mobile module.
- Fullscreen games, multiple monitors, mixed DPI, engine reloads, and protected games need validation in your integration. The [desktop validation matrix](../architecture/desktop-validation-matrix.md) records those checks separately from the native sample proof runs.

## Samples and validation

Build the macOS sample with `swift build --package-path Desktop --product StashNativeDesktopSample`. Build the Windows sample with `Desktop/Windows/build_plugin.ps1 -Arch x64 -RunTests`, selecting the installed Visual Studio generator when needed. Both samples use the same Howling Woods test instance as mobile.

The samples have four screens: Test, Settings, Sample Shop, and Instances. Generate checkout or webshop links, edit request payloads, configure card dimensions and dismissal, and inspect callback summaries. Sample Shop uses the mobile samples' products and artwork, with local demo inventory after payment success. Production games must verify and grant purchases on their backend.

Instances and payloads persist in macOS Keychain or a Windows DPAPI-protected file. Import and export use the mobile samples' JSON format. Exports contain ingress secrets; share them only with trusted testers. Generated checkout links stay in memory.

`Desktop/macOS/build_sample.sh` builds a universal `.app` with its local UI and validation pages under `$HS_TEMP` (or `~/Temp`). Set `OUT_DIR` to choose another output directory. Windows builds copy those resources beside the sample executable; keep them together when distributing it. Run either sample with `-stash-ui-proof` to check settings, instance editing, payloads, import/export, callback display, and the shop UI.

The sample's `-stash-auto local`, `sizes`, and `secure` modes check the offline bridge round trip, expand/collapse, and blocked insecure navigation. `-stash-auto remote -stash-url <checkout-url>` checks that a backend-generated checkout loads. On Windows, run `Desktop/Windows/build-x64/Release/StashNativeDesktopTests.exe --standalone-proof` in an interactive desktop session to check that an expanded standalone card fits inside the work area. Real payment and game-engine testing remains part of the validation matrix.

Implementation details: [macOS](../architecture/desktop-macos.md) and [Windows](../architecture/desktop-windows.md).
