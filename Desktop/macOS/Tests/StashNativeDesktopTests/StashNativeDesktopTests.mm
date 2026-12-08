//
//  StashNativeDesktopTests.mm
//  StashNativeDesktopTests
//
//  Facade and ABI checks that need the macOS host (the shared contract has its own C++ tests).
//

#import <XCTest/XCTest.h>
#import "StashNative.h"
#import "StashNativeCardPrivate.h"

#include <algorithm>
#include <atomic>
#include <string>
#include <unistd.h>

#include "StashDesktopConfig.h"
#include "StashNativeDesktop.h"
#include "StashSdkScript.h"

#include <vector>

static std::string gLastEventType;
static std::string gLastEventPayload;
static std::vector<std::string> gEventTypes;

static void STASH_NATIVE_DESKTOP_CALL RecordEvent(const char *type, const char *payload, void *userData) {
    (void)userData;
    gLastEventType = type ?: "";
    gLastEventPayload = payload ?: "";
    gEventTypes.push_back(gLastEventType);
}

// Stands in for a game's view (a Metal view takes key events as first responder).
@interface StashFocusableView : NSView
@end

@implementation StashFocusableView
- (BOOL)acceptsFirstResponder {
    return YES;
}
@end

@interface StashRecordingDelegate : NSObject <StashNativeDelegate>
@property (nonatomic) NSUInteger successCount;
@end

@implementation StashRecordingDelegate
- (void)stashNativeDidCompletePaymentWithOrder:(NSString *)order {
    (void)order;
    self.successCount++;
}
@end

@interface StashNativeDesktopTests : XCTestCase
@end

@implementation StashNativeDesktopTests

- (void)testSdkVersionMatchesAbiVersion {
    XCTAssertEqualObjects([StashNative getVersion], @STASH_NATIVE_DESKTOP_VERSION);
    XCTAssertEqual(strcmp(StashNativeDesktop_GetVersion(), STASH_NATIVE_DESKTOP_VERSION), 0);
    XCTAssertTrue([[StashNative getVersion] containsString:@"."]);
}

- (void)testSharedInstanceReturnsSameObject {
    XCTAssertTrue([StashNative sharedInstance] == [StashNative sharedInstance]);
}

// The iOS defaults.
- (void)testCardConfigDefaults {
    StashNativeCardConfig *cfg = [[StashNativeCardConfig alloc] init];
    XCTAssertEqual(cfg.preferredContentWidth, 400);
    XCTAssertEqual(cfg.preferredContentHeight, 560);
    XCTAssertEqual(cfg.maximumContentHeight, 720);
    XCTAssertEqual(cfg.edgeMargin, 16);
    XCTAssertTrue(cfg.allowDismiss);
    XCTAssertTrue(cfg.autoClose);
    XCTAssertEqual(cfg.presentation, StashNativePresentationAttached);
}

// Copied and normalized at the opening boundary: invalid values take the defaults.
- (void)testCardConfigIsCopiedAndNormalized {
    StashNativeCardConfig *cfg = [[StashNativeCardConfig alloc] init];
    cfg.preferredContentWidth = 480;
    cfg.maximumContentHeight = 0;
    cfg.allowDismiss = NO;
    cfg.presentation = StashNativePresentationWindow;
    StashNativeCardConfig *copy = [cfg copy];
    XCTAssertEqual(copy.preferredContentWidth, 480);
    XCTAssertEqual(copy.presentation, StashNativePresentationWindow);
    stash::desktop::SurfaceConfig c = StashSurfaceConfigFromCardConfig(cfg);
    XCTAssertEqual(c.preferredContentWidth, 480);
    XCTAssertEqual(c.maximumContentHeight, 0);
    XCTAssertFalse(c.allowDismiss);
    XCTAssertTrue(c.presentation == stash::desktop::Presentation::Window);
    cfg.preferredContentWidth = NAN;
    cfg.preferredContentHeight = -3;
    cfg.maximumContentHeight = -1;
    cfg.edgeMargin = INFINITY;
    c = StashSurfaceConfigFromCardConfig(cfg);
    XCTAssertEqual(c.preferredContentWidth, 400);
    XCTAssertEqual(c.preferredContentHeight, 560);
    XCTAssertEqual(c.maximumContentHeight, 720);
    XCTAssertEqual(c.edgeMargin, 16);
    c = StashSurfaceConfigFromCardConfig(nil);
    XCTAssertEqual(c.preferredContentHeight, 560);
}

- (void)testInitialStateNotPresentedNotProcessing {
    StashNative *card = [StashNative sharedInstance];
    XCTAssertFalse(card.isCurrentlyPresented);
    XCTAssertFalse(card.isPurchaseProcessing);
    XCTAssertEqual(StashNativeDesktop_IsCurrentlyPresented(), 0);
    XCTAssertEqual(StashNativeDesktop_IsPurchaseProcessing(), 0);
}

- (void)testEmptyUrlsDoNotCrashOrPresent {
    StashNative *card = [StashNative sharedInstance];
    [card openCardWithURL:@"" config:nil];
    [card openBrowserWithURL:@""];
    StashNativeDesktop_OpenCard("", "{}");
    StashNativeDesktop_OpenBrowser(nullptr);
    XCTAssertFalse(card.isCurrentlyPresented);
}

- (void)testResetAndDismissWithoutPresentationAreSafe {
    StashNative *card = [StashNative sharedInstance];
    [card dismiss];
    [card resetPresentationState];
    StashNativeDesktop_Dismiss();
    StashNativeDesktop_ResetPresentationState();
    XCTAssertFalse(card.isCurrentlyPresented);
}

- (void)testInspectableFlagRoundTrip {
    [StashNative setInspectableWebViewsEnabled:YES];
    XCTAssertTrue([StashNative isInspectableWebViewsEnabled]);
    StashNativeDesktop_SetInspectableWebViewsEnabled(0);
    XCTAssertFalse([StashNative isInspectableWebViewsEnabled]);
}

- (void)testWebKitScriptUsesMessageHandlers {
    std::string script = STASH_SDK_SCRIPT_WEBKIT;
    XCTAssertTrue(script.find("window.webkit.messageHandlers[n].postMessage(d)") != std::string::npos);
    XCTAssertTrue(script.find("s.openLink=") != std::string::npos);
    XCTAssertTrue(script.find("messageHandlers." STASH_SDK_MSG_TELEMETRY ".postMessage({})") != std::string::npos);
}

// An attached presentation ends with its host window; a later open must not be refused.
- (void)testHostWindowCloseEndsAttachedPresentation {
    [NSApplication sharedApplication];
    NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 900, 700)
                                                   styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable
                                                     backing:NSBackingStoreBuffered
                                                       defer:NO];
    window.releasedWhenClosed = NO;
    StashNative *card = [StashNative sharedInstance];
    card.hostWindow = window;
    [card openCardWithURL:@"data:text/html,<p>stash</p>" config:nil];
    XCTAssertTrue(card.isCurrentlyPresented);

    [window close];
    XCTAssertFalse(card.isCurrentlyPresented);

    NSWindow *second = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 900, 700)
                                                   styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable
                                                     backing:NSBackingStoreBuffered
                                                       defer:NO];
    second.releasedWhenClosed = NO;
    card.hostWindow = second;
    [card openCardWithURL:@"data:text/html,<p>again</p>" config:nil];
    XCTAssertTrue(card.isCurrentlyPresented);
    [card resetPresentationState];
    XCTAssertFalse(card.isCurrentlyPresented);
    card.hostWindow = nil;
    [second close];
}

// A WebKit string message with U+0000 inside goes through the core as bytes and reaches the
// ABI callback as U+FFFD followed by the rest, not truncated at the NUL.
- (void)testEmbeddedNulInStringMessageReachesCallbackAsReplacementCharacter {
    [NSApplication sharedApplication];
    NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 900, 700)
                                                   styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable
                                                     backing:NSBackingStoreBuffered
                                                       defer:NO];
    window.releasedWhenClosed = NO;
    StashNative *card = [StashNative sharedInstance];
    card.hostWindow = window;
    gLastEventType.clear();
    gLastEventPayload.clear();
    StashNativeDesktop_SetEventCallback(RecordEvent, nullptr);
    [card openCardWithURL:@"data:text/html,<p>stash</p>" config:nil];
    XCTAssertTrue(card.isCurrentlyPresented);

    StashDesktopCore *core = [StashDesktopCore sharedInstance];
    NSString *body = [NSString stringWithFormat:@"order%C1", (unichar)0];
    XCTAssertEqual(body.length, (NSUInteger)7);
    [core handleMessageNamed:@STASH_SDK_MSG_PAYMENT_SUCCESS body:body fromWebView:core.liveWebView];
    [[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.3]];

    XCTAssertEqual(gLastEventType, std::string(STASH_NATIVE_DESKTOP_EVENT_PAYMENT_SUCCESS));
    XCTAssertEqual(gLastEventPayload, std::string("order\xEF\xBF\xBD" "1"));
    XCTAssertFalse(card.isCurrentlyPresented);

    StashNativeDesktop_SetEventCallback(nullptr, nullptr);
    [card resetPresentationState];
    card.hostWindow = nil;
    [window close];
}

// Off the main thread, SetEventCallback and Shutdown take effect on the calling thread: they
// return while the main thread is busy (a main thread waiting for the caller would otherwise
// deadlock), and an event already queued on the main queue never reaches the cleared callback.
- (void)testOffMainCallbackChangesDoNotWaitForTheMainThread {
    StashNativeDesktop_SetEventCallback(RecordEvent, nullptr);
    gEventTypes.clear();
    auto returned = std::make_shared<std::atomic<bool>>(false);
    // Queued before the callback is cleared; delivered only when the main thread runs again.
    [[StashDesktopCore sharedInstance] dispatchEventType:STASH_NATIVE_DESKTOP_EVENT_PAYMENT_FAILURE payload:""];
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        StashNativeDesktop_SetEventCallback(nullptr, nullptr);
        StashNativeDesktop_Shutdown();
        returned->store(true);
    });
    // The main thread does not run its loop here: both calls must return anyway.
    for (int i = 0; i < 300 && !returned->load(); i++) {
        usleep(10000);
    }
    XCTAssertTrue(returned->load());
    [[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.3]];
    XCTAssertTrue(gEventTypes.empty());
}

- (void)testPrewarmThenImmediateOpenReportsOnePageLoaded {
    [NSApplication sharedApplication];
    NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 900, 700)
                                                   styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable
                                                     backing:NSBackingStoreBuffered
                                                       defer:NO];
    window.releasedWhenClosed = NO;
    StashNative *card = [StashNative sharedInstance];
    card.hostWindow = window;
    gEventTypes.clear();
    StashNativeDesktop_SetEventCallback(RecordEvent, nullptr);
    [card prewarm];
    [card openCardWithURL:@"data:text/html,<p>stash</p>" config:nil];
    // A first WebKit launch on a slow machine can take seconds; once pageLoaded arrives, the loop
    // runs on briefly so a duplicate would be caught.
    NSDate *deadline = [NSDate dateWithTimeIntervalSinceNow:15];
    NSDate *settle = nil;
    while ([deadline timeIntervalSinceNow] > 0) {
        [[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.05]];
        if (!settle && std::count(gEventTypes.begin(), gEventTypes.end(), std::string(STASH_NATIVE_DESKTOP_EVENT_PAGE_LOADED)) > 0) {
            settle = [NSDate dateWithTimeIntervalSinceNow:0.8];
        }
        if (settle && [settle timeIntervalSinceNow] < 0) {
            break;
        }
    }
    size_t loaded = std::count(gEventTypes.begin(), gEventTypes.end(), std::string(STASH_NATIVE_DESKTOP_EVENT_PAGE_LOADED));
    XCTAssertEqual(loaded, (size_t)1);
    XCTAssertFalse(gEventTypes.empty());
    XCTAssertEqual(gEventTypes.front(), std::string(STASH_NATIVE_DESKTOP_EVENT_NAVIGATION));
    XCTAssertTrue(card.isCurrentlyPresented);
    StashNativeDesktop_SetEventCallback(nullptr, nullptr);
    [card resetPresentationState];
    card.hostWindow = nil;
    [window close];
}

// An iframe can reach the message handlers even though the bridge script runs in the main frame
// only. Its messages are dropped; the top document's still arrive.
- (void)testSubframeMessagesDoNotReachTheHost {
    [NSApplication sharedApplication];
    NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 900, 700)
                                                   styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable
                                                     backing:NSBackingStoreBuffered
                                                       defer:NO];
    window.releasedWhenClosed = NO;
    StashNative *card = [StashNative sharedInstance];
    card.hostWindow = window;
    gEventTypes.clear();
    StashNativeDesktop_SetEventCallback(RecordEvent, nullptr);
    // The iframe posts a payment success at once; the top document posts a failure 600 ms later.
    NSString *page = @"<iframe srcdoc=\"<script>window.webkit.messageHandlers.stashPaymentSuccess.postMessage('FROM_SUBFRAME')</script>\"></iframe>"
                     @"<script>setTimeout(function(){window.webkit.messageHandlers.stashPaymentFailure.postMessage('')},600)</script>";
    NSString *url = [@"data:text/html," stringByAppendingString:
        [page stringByAddingPercentEncodingWithAllowedCharacters:NSCharacterSet.alphanumericCharacterSet]];
    [card openCardWithURL:url config:nil];
    NSDate *deadline = [NSDate dateWithTimeIntervalSinceNow:5];
    while ([deadline timeIntervalSinceNow] > 0 &&
           std::count(gEventTypes.begin(), gEventTypes.end(), std::string(STASH_NATIVE_DESKTOP_EVENT_PAYMENT_FAILURE)) == 0) {
        [[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.05]];
    }
    XCTAssertEqual(std::count(gEventTypes.begin(), gEventTypes.end(), std::string(STASH_NATIVE_DESKTOP_EVENT_PAYMENT_SUCCESS)), 0);
    XCTAssertEqual(std::count(gEventTypes.begin(), gEventTypes.end(), std::string(STASH_NATIVE_DESKTOP_EVENT_PAYMENT_FAILURE)), 1);
    StashNativeDesktop_SetEventCallback(nullptr, nullptr);
    [card resetPresentationState];
    card.hostWindow = nil;
    [window close];
}

// getTelemetry() resolves through the reply handler with the 3.x schema and this Mac's values.
- (void)testGetTelemetryResolvesWithTheSnapshot {
    [NSApplication sharedApplication];
    NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 900, 700)
                                                   styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable
                                                     backing:NSBackingStoreBuffered
                                                       defer:NO];
    window.releasedWhenClosed = NO;
    StashNative *card = [StashNative sharedInstance];
    card.hostWindow = window;
    gEventTypes.clear();
    gLastEventPayload.clear();
    StashNativeDesktop_SetEventCallback(RecordEvent, nullptr);
    NSString *page = @"<script>window.stash_sdk.getTelemetry().then(function(t){window.stash_sdk.onPaymentSuccess(t);},"
                     @"function(e){window.stash_sdk.onPaymentFailure();});</script>";
    NSString *url = [@"data:text/html," stringByAppendingString:
        [page stringByAddingPercentEncodingWithAllowedCharacters:NSCharacterSet.alphanumericCharacterSet]];
    [card openCardWithURL:url config:nil];
    NSDate *deadline = [NSDate dateWithTimeIntervalSinceNow:5];
    while ([deadline timeIntervalSinceNow] > 0 && card.isCurrentlyPresented) {
        [[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.05]];
    }
    XCTAssertEqual(gLastEventType, std::string(STASH_NATIVE_DESKTOP_EVENT_PAYMENT_SUCCESS));
    NSData *data = [NSData dataWithBytes:gLastEventPayload.data() length:gLastEventPayload.size()];
    NSDictionary *telemetry = [NSJSONSerialization JSONObjectWithData:data options:0 error:nil];
    XCTAssertEqualObjects(telemetry[@"schemaVersion"], @1);
    XCTAssertEqualObjects(telemetry[@"platform"], @"macos");
    XCTAssertEqualObjects(telemetry[@"hardware"][@"manufacturer"], @"Apple");
    XCTAssertTrue([telemetry[@"hardware"][@"memoryBytes"] longLongValue] > 0);
    XCTAssertEqualObjects(telemetry[@"runtime"][@"sdkVersion"], @STASH_NATIVE_DESKTOP_VERSION);
    XCTAssertEqualObjects(telemetry[@"runtime"][@"webViewEngine"], @"webkit");
    XCTAssertEqualObjects(telemetry[@"presentation"][@"state"], @"resting");
    XCTAssertTrue([telemetry[@"presentation"][@"window"][@"width"] doubleValue] > 0);
    XCTAssertEqualObjects(telemetry[@"presentation"][@"keyboardVisible"], [NSNull null]);
    XCTAssertTrue([telemetry[@"timing"][@"firstCallAt"] longLongValue] > 0);
    StashNativeDesktop_SetEventCallback(nullptr, nullptr);
    [card resetPresentationState];
    card.hostWindow = nil;
    [window close];
}

static NSWindow *StashTestHostWindow(void) {
    [NSApplication sharedApplication];
    NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 900, 700)
                                                   styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable
                                                     backing:NSBackingStoreBuffered
                                                       defer:NO];
    window.releasedWhenClosed = NO;
    return window;
}

static NSString *StashTestPage(NSString *html) {
    return [@"data:text/html," stringByAppendingString:
        [html stringByAddingPercentEncodingWithAllowedCharacters:NSCharacterSet.alphanumericCharacterSet]];
}

static void StashRunLoop(NSTimeInterval seconds) {
    [[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
}

// Runs the main loop until the condition holds or the deadline passes; CI machines are slow.
static BOOL StashWaitFor(NSTimeInterval seconds, BOOL (^condition)(void)) {
    NSDate *deadline = [NSDate dateWithTimeIntervalSinceNow:seconds];
    while (!condition() && [deadline timeIntervalSinceNow] > 0) {
        StashRunLoop(0.05);
    }
    return condition();
}

// expand() and collapse() resize the card between the resting and the expanded height, keeping
// the same webview. A 900 x 700 host leaves 668 of height after the 16 margins: 400 x 560 resting,
// 668 expanded.
- (void)testExpandAndCollapseResizeTheCard {
    NSWindow *window = StashTestHostWindow();
    StashNative *card = [StashNative sharedInstance];
    card.hostWindow = window;
    [card openCardWithURL:StashTestPage(@"<script>window.stash_sdk.expand();</script>") config:nil];
    WKWebView *webView = [StashDesktopCore sharedInstance].liveWebView;
    XCTAssertEqual(webView.frame.size.width, 400);
    XCTAssertEqual(webView.frame.size.height, 560);
    XCTAssertTrue(StashWaitFor(15, ^BOOL { return webView.frame.size.height == 668; }));
    XCTAssertEqual([StashDesktopCore sharedInstance].liveWebView, webView);
    XCTAssertEqual(webView.frame.size.width, 400);
    // The page collapses the card again; the same webview goes back to the resting height.
    [webView evaluateJavaScript:@"window.stash_sdk.collapse()" completionHandler:nil];
    XCTAssertTrue(StashWaitFor(15, ^BOOL { return webView.frame.size.height == 560; }));
    XCTAssertEqual([StashDesktopCore sharedInstance].liveWebView, webView);
    [card resetPresentationState];
    card.hostWindow = nil;
    [window close];
}

// The card gives keyboard focus back to what had it in the game window: the game's own view, or
// a text field the player was typing in.
- (void)testKeyboardFocusReturnsToTheGame {
    NSWindow *window = StashTestHostWindow();
    StashFocusableView *game = [[StashFocusableView alloc] initWithFrame:NSMakeRect(0, 0, 900, 700)];
    [window.contentView addSubview:game];
    [window makeFirstResponder:game];
    StashNative *card = [StashNative sharedInstance];
    card.hostWindow = window;
    [card openCardWithURL:@"data:text/html,<p>stash</p>" config:nil];
    XCTAssertNotEqual(window.firstResponder, game);
    [card dismiss];
    XCTAssertEqual(window.firstResponder, game);

    NSTextField *field = [[NSTextField alloc] initWithFrame:NSMakeRect(10, 10, 100, 24)];
    [window.contentView addSubview:field];
    [window makeFirstResponder:field];
    [card openCardWithURL:@"data:text/html,<p>stash</p>" config:nil];
    [card dismiss];
    NSResponder *editing = window.firstResponder;
    XCTAssertTrue(editing == field || ([editing isKindOfClass:[NSTextView class]] && ((NSTextView *)editing).delegate == (id)field));
    card.hostWindow = nil;
    [window close];
}

- (void)testShutdownThenRegisterPreservesNewCallbackAndDropsQueuedEvents {
    StashDesktopCore *core = [StashDesktopCore sharedInstance];
    gEventTypes.clear();
    StashNativeDesktop_SetEventCallback(RecordEvent, nullptr);
    [core dispatchEventType:STASH_NATIVE_DESKTOP_EVENT_PAYMENT_SUCCESS payload:"old-order"];
    auto done = std::make_shared<std::atomic<bool>>(false);
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
        StashNativeDesktop_Shutdown();
        StashNativeDesktop_SetEventCallback(RecordEvent, nullptr);
        StashNativeDesktop_OpenCard("data:text/html,<p>new checkout</p>", "{}");
        *done = true;
    });
    NSDate *deadline = [NSDate dateWithTimeIntervalSinceNow:3];
    while (!done->load() && deadline.timeIntervalSinceNow > 0) {
        usleep(1000);
    }
    XCTAssertTrue(done->load());
    XCTAssertTrue(StashWaitFor(15, ^BOOL {
        return std::count(gEventTypes.begin(), gEventTypes.end(), std::string(STASH_NATIVE_DESKTOP_EVENT_PAGE_LOADED)) > 0;
    }));
    XCTAssertEqual(std::count(gEventTypes.begin(), gEventTypes.end(), std::string(STASH_NATIVE_DESKTOP_EVENT_PAYMENT_SUCCESS)), 0);
    StashNativeDesktop_Shutdown();
}

- (void)testExpandedStandaloneWindowFitsVisibleScreen {
    StashNative *card = [StashNative sharedInstance];
    StashNativeCardConfig *config = [[StashNativeCardConfig alloc] init];
    config.presentation = StashNativePresentationWindow;
    config.maximumContentHeight = 0;
    config.edgeMargin = 0;
    [card openCardWithURL:@"data:text/html,<p>stash</p>" config:config];
    StashNativeCardPresenter *presenter = [StashDesktopCore sharedInstance].presenter;
    [presenter setExpanded:YES animated:NO];
    NSWindow *window = presenter.sheetWindow;
    NSRect visible = window.screen.visibleFrame;
    XCTAssertTrue(NSContainsRect(visible, window.frame));
    XCTAssertEqualWithAccuracy(window.contentView.bounds.size.width, 400, 1);
    [card resetPresentationState];
}

- (void)testClearingCCallbackPreservesIndependentDelegateDelivery {
    StashNative *card = [StashNative sharedInstance];
    StashRecordingDelegate *delegate = [[StashRecordingDelegate alloc] init];
    card.delegate = delegate;
    gEventTypes.clear();
    StashNativeDesktop_SetEventCallback(RecordEvent, nullptr);
    [[StashDesktopCore sharedInstance] dispatchEventType:STASH_NATIVE_DESKTOP_EVENT_PAYMENT_SUCCESS payload:"order"];
    StashNativeDesktop_SetEventCallback(nullptr, nullptr);
    XCTAssertTrue(StashWaitFor(3, ^BOOL { return delegate.successCount == 1; }));
    XCTAssertTrue(gEventTypes.empty());
    card.delegate = nil;
}

- (void)testMainThreadOpenOvertakesPendingShutdownWithoutBeingClosed {
    StashNative *card = [StashNative sharedInstance];
    [card openCardWithURL:@"data:text/html,<p>old checkout</p>" config:nil];
    auto done = std::make_shared<std::atomic<bool>>(false);
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
        StashNativeDesktop_Shutdown();
        done->store(true);
    });
    NSDate *deadline = [NSDate dateWithTimeIntervalSinceNow:3];
    while (!done->load() && deadline.timeIntervalSinceNow > 0) {
        usleep(1000);
    }
    XCTAssertTrue(done->load());
    gEventTypes.clear();
    StashNativeDesktop_SetEventCallback(RecordEvent, nullptr);
    [card openCardWithURL:@"data:text/html,<p>new checkout</p>" config:nil];
    XCTAssertTrue(StashWaitFor(15, ^BOOL {
        return std::count(gEventTypes.begin(), gEventTypes.end(), std::string(STASH_NATIVE_DESKTOP_EVENT_PAGE_LOADED)) > 0;
    }));
    XCTAssertTrue(card.isCurrentlyPresented);
    StashNativeDesktop_Shutdown();
}

- (void)testQueuedShutdownOpenShutdownKeepsCallOrder {
    auto done = std::make_shared<std::atomic<bool>>(false);
    auto drained = std::make_shared<std::atomic<bool>>(false);
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
        StashNativeDesktop_Shutdown();
        StashNativeDesktop_OpenCard("data:text/html,<p>checkout</p>", "{}");
        StashNativeDesktop_Shutdown();
        dispatch_async(dispatch_get_main_queue(), ^{ drained->store(true); });
        done->store(true);
    });
    NSDate *deadline = [NSDate dateWithTimeIntervalSinceNow:3];
    while (!done->load() && deadline.timeIntervalSinceNow > 0) {
        usleep(1000);
    }
    XCTAssertTrue(done->load());
    XCTAssertTrue(StashWaitFor(3, ^BOOL { return drained->load(); }));
    XCTAssertFalse(StashNativeDesktop_IsCurrentlyPresented());
}

- (void)testShutdownClearsState {
    StashNative *card = [StashNative sharedInstance];
    [card prewarm];
    [card shutdown];
    StashNativeDesktop_Prewarm();
    StashNativeDesktop_Shutdown();
    XCTAssertFalse(card.isCurrentlyPresented);
}

@end
