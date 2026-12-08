# Stash Native SDK project rules

Stash Native hosts checkout web content in native card and browser presentations. Native apps and Unity/Unreal wrappers consume it. These rules apply to every agent working in this repository.

## Temporary files

Put temporary scripts, screenshots, logs, build outputs, source snapshots, and audit reports in `$HS_TEMP`. If it is unset, use `~/Temp` and create it if needed. On Windows, use the same environment variable or the current user's home `Temp` directory. Only requested project deliverables belong in the repository.

## Architecture

- iOS: Objective-C `StashNative` facade owns the active `StashCardSession`, which hosts checkout, the browser handoff, and the scanner. The card controller separates lifecycle/layout from its Keyboard, Gestures, and Presentation categories. Configs, Geometry, Theme, ViewUtils, Internal, and WebViewDelegates contain other focused implementation units; internal interfaces live in `StashNativePrivate.h`. The QR scanner is the separate `StashNativeCodeLink` target (the only code linking AVFoundation), found at runtime through the `StashNativeScannerSupport.h` contract; the core must stay free of camera references. Distribution uses SPM and one XCFramework per module.
- Android: Java `StashNative` facade, internal `StashNativePlugin`, and same-process `StashCardActivity` hosting checkout or the scanner. `StashPresentationController` owns responsive layout and state; package-private support classes handle WebView, bridge, and browser concerns. The QR scanner is the separate `stashnative-codelink` module (CameraX, ZXing, camera permission), resolved by reflection through the `StashScannerContent` / `StashScannerHost` contract; the core AAR declares no camera permission. Distribution uses one AAR per module.
- Desktop: `Desktop/shared` contains the C++17 session, configuration, URL, theme, JSON, and JS bridge contract. The macOS host uses Objective-C++/AppKit/WKWebView with a Swift sample; Windows uses C++/Win32/WebView2 with a C++ sample. Both export `Desktop/include/StashNativeDesktop.h` through a bundle or DLL.
- Desktop lives on main under `Desktop/` and is not released yet. Its facades are named like the mobile SDKs (`StashNative` with `StashNativeDelegate` on macOS as on iOS, `StashNative` with `StashNativeListener` and `CardConfig` on Windows as on Android), its C ABI events use the mobile wrapper names, and its bridge is the mobile 3.1 `window.stash_sdk`. Its checks run in `.github/workflows/desktop.yml`, outside the mobile release's validation. Its docs are in `docs/architecture/desktop-*.md`, out of the site's navigation until it ships. The older `desktop/*` branches are history.
- `window.stash_sdk` is the shared page contract; `docs/stash-sdk-js.md` describes it. Read documentation from the same revision as the implementation being examined.

## Compatibility requirements

- Preserve the current major version's public APIs and observable callback behavior. The native 3.0 migration deliberately removes modal, background-color configuration, legacy sizing, popup, and ambient-host APIs; Unity/Unreal wrapper migration and desktop adoption are separate work. The full list of 3.0 breaking changes is in the 3.0.0 changelog entry at commit `87ab82c` (`git show 87ab82c:CHANGELOG.md`).
- Preserve iOS ARC and non-ARC compatibility, including the delegate property's `__has_feature(objc_arc)` guard. An ARC build alone does not verify non-ARC consumers.
- Android checkout runs in the host app process. Do not introduce an `android:process` isolate.
- Preserve existing JS handler spellings, including `stashNativement*`; they are compatibility names.
- Desktop C exports, calling conventions, UTF-8 strings, callback payloads, and ownership rules are wrapper contracts. Preserve both native facades and the C ABI.
- No emojis in code, comments, or documentation. Keep comments terse, direct, and useful.

## Code patterns

### Bridge and callbacks

Mirror changes to common bridge behavior in every implementation present in the target release, and update the bridge specification and test page. Injection sources are `StashWebViewUtils.JS_SDK_SCRIPT` on Android, `StashBridgeScript()` in iOS `StashNativeViewUtils.m`, and `Desktop/shared/StashSdkScript.h` for both desktop hosts. Android's `getTelemetry` script lives in `StashTelemetrySupport`.

Desktop callback ordering, once-guards, processing locks, navigation decisions, and dismissal semantics belong in the shared `Session`. Hosts own platform plumbing. Preserve documented differences: macOS marshals operations to the main queue; Windows operations use the host window's message-loop thread, with explicitly documented atomic queries treated separately. Desktop browser handoff does not promise a browser-closed callback.

### Sizing and presentation

- iOS cards use one `UISheetPresentationController` implementation across iPhone, Duo, and iPad. Handle device differences through layout and configuration. Do not add a separate card presenter, custom renderer, or simulated system feedback for a device family.

- Mobile 3.0 uses logical content dimensions and current window geometry. Normalize configuration and copy it at the opening boundary; constructor defaults alone are not validation. Available space wins over requested dimensions.
- Card height comes only from configuration: the resting `preferredContentHeight` and the expanded maximum. Page content never sizes the card.
- Preserve the live WebView, document, form state, and semantic resting/expanded selection across resizing. Keyboard accommodation is temporary. On iPhone, portrait checkout uses an SDK-owned UIKit window and scoped orientation overrides, preserving game controller restrictions. Reuse the same native card and WebView, restore orientation before key-window handoff, and ignore the portrait flag on iPad.
- Respect iOS safe areas through the view helpers and Android system insets through `StashWindowCompat` and its fallback chain.
- Desktop cards use the mobile card config (`preferredContentWidth`, `preferredContentHeight`, `maximumContentHeight`, `edgeMargin`), normalized at the opening boundary, with `resolveCardGeometry` in `Desktop/shared` for both hosts: available space in the host window (minus the edge margin) wins, `expand()` and `collapse()` move between the resting and expanded heights on the live webview. The card has no native header; the page draws its own close control. Desktop adds only `presentation` (attached or a standalone window) and the debug-only `allowFileUrls`. Do not impose portrait behavior or popup APIs on desktop.
- Android card resize currently uses per-frame layout updates. The previous audit guidance records this as an accepted cost after an unsuccessful pin-and-clip approach. Preserve that context; new regressions still need evidence and measurement.

### Android integration

- Keep sample UI and test dependencies out of the SDK runtime graph. Check source/resource usage and resolved transitive dependencies before adding libraries or version-alignment platforms; retain only what the SDK's supported behavior needs.
- Runtime reflection around optional/older dependencies must catch `Throwable` and degrade gracefully. Missing optional libraries must not crash the SDK. Follow `StashWindowCompat` and `StashUrlLauncher`; test reflection used to inspect internals is a different context.
- Keep consumer shrinking rules narrow and sufficient for the public API and reflection/bridge contracts. Do not add blanket keep rules or assume internal classes are already obfuscated in an unminified AAR.
- `StashCardActivity` communicates with the plugin through `StashCheckoutBridge` package-local broadcasts in the same process, with a non-exported receiver on API 33+ and a host-specific signature permission on API 21–32.
- `StashNativeBrowserProxyActivity` consumes Custom Tabs results internally. Hosts do not forward `onActivityResult`; `StashCustomTabsEngagement` supplies the browser-close fallback.

### iOS state and file membership

The facade owns the active session; the session owns checkout state, callbacks, WebView, and presentation lifetime. View controllers own layout and platform presentation details. Declare internal interfaces in `StashNativePrivate.h`; other implementation files import it. Keep single-file constants `static`. Account for ARC and non-ARC ownership when changing lifecycle or asynchronous work.

Add new iOS implementation files to `StashNative.xcodeproj` as well as the source tree. SPM discovers files automatically; the Xcode project does not.

## Builds and tests

Discover installed toolchains and simulator IDs. Use temporary source copies or redirect every generated output under the temporary root. The [audit verification reference](.agents/skills/stash-native-audit/references/verification.md) gives commands and required execution contexts.

| Target | Validation |
|---|---|
| Android SDK and sample | JDK 17; Gradle `assembleRelease` and `testDebugUnitTest` for `:stashnative` and `:stashnative-codelink`, `:sample:testDebugUnitTest`, `:sample:assembleDebug`, `:sample:assembleRelease`; the `:consumer` R8 flavor matrix (`assembleCurrentRelease`, `assembleLegacyRelease`, `assembleAbsentRelease`, `assembleCameraOnlyRelease`, `assembleLegacyCameraRelease`, `assembleNoCamera2Release`, `assembleNoLifecycleRelease`); Android Lint and repository Checkstyle configuration over the library, CodeLink, and sample sources. |
| iOS SDK | `xcodebuild` build, analyze, and non-ARC build of the `StashNative` and `StashNativeCodeLink` schemes, and both schemes from the root `Package.swift`; run the `StashNativeTests` Xcode scheme on an available iOS Simulator for its UIKit app host. Do not use macOS `swift test` for the iOS package. |
| iOS sample | Simulator build, SwiftLint using `.swiftlint.yml`, and `iOS/Sample/Tests/run_regressions.py`; device testing for platform behavior. |
| Desktop shared contract | CMake/CTest against `Desktop/shared`, independently of either UI host. |
| macOS SDK and sample | `swift build`/`swift test` from `Desktop`, bundle export/architecture checks, SwiftLint, Clang analysis, and sample `-stash-auto local`/`secure` proof runs. |
| Windows SDK and sample | Windows, Visual Studio C++ workload, an explicit installed CMake generator, x64 build, CTest, DLL export checks, and WebView2 sample proof runs. |

Android tests use JUnit and Robolectric. `returnDefaultValues = true` also exists: determine which tests use real logic, shadows, or default-returning Android stubs. WebView-dependent behavior needs integration/runtime checks, but pure logic and lifecycle seams can still have useful automated tests.

Desktop shared tests can run without Windows. They do not establish that the Windows DLL, Win32 UI, or WebView2 works. Record unavailable host/device checks as unverified. Inspect CI results for the exact revision before treating them as evidence.

## Versions and samples

When releasing, keep version declarations and artifacts aligned within that release:

- iOS `+getVersion` in `StashNative.m` and relevant bundle metadata.
- Android `SDK_VERSION` in `StashNative.java`.
- Desktop `STASH_NATIVE_DESKTOP_VERSION` and its numeric parts in `Desktop/include/StashNativeDesktopVersion.h`, and the macOS sample's `Desktop/macOS/Sample/Info.plist`.
- Changelog and release-workflow version gates.

Different development branches may intentionally carry different release versions; a mixed-revision audit must say so.

Samples under `Android/sample`, `iOS/Sample`, `Desktop/macOS/Sample`, and `Desktop/Windows/Sample` are integration references. Keep credential handling, lifecycle use, callback examples, and setup instructions clear. Sample-side request signing is demonstration behavior; production ingress secrets belong on a backend.

## Audit skill

For a full SDK/sample audit, quality assessment, or remediation of audit findings, load [stash-native-audit](.agents/skills/stash-native-audit/SKILL.md). It covers iOS, Android, macOS, Windows, their samples, and the shared desktop contract.

- Codex/Agent Skills: `$stash-native-audit` with optional `audit`, `status`, or `fix` instructions.
- Claude: `/stash-native-audit` with the same modes.
- Other agents: read the linked `SKILL.md` and follow the requested mode directly.

The default is a report. Fixing, committing, and publishing are separate actions governed by the user's request. Ordinary edits do not require a full audit.
