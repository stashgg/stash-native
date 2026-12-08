//
//  StashNativeDesktopExports.mm
//  StashNativeDesktop
//
//  C ABI (Desktop/include/StashNativeDesktop.h) over the core. Every call is marshalled to the
//  main queue except the atomic state reads and GetVersion.
//

#import "StashNativeCardPrivate.h"

#include <string>

static void StashRunOnMain(dispatch_block_t block) {
    StashDesktopCore *core = [StashDesktopCore sharedInstance];
    uint64_t token = [core pendingShutdownToken];
    dispatch_block_t operation = ^{
        [core completeShutdownThrough:token];
        block();
    };
    if ([NSThread isMainThread]) {
        operation();
    } else {
        dispatch_async(dispatch_get_main_queue(), operation);
    }
}

static NSString *StashStringFromC(const char *s) {
    if (s == nullptr) {
        return @"";
    }
    NSString *converted = [NSString stringWithUTF8String:s];
    return converted ?: @"";
}

extern "C" {

// A lifetime barrier (a managed domain about to unload, a callback about to become invalid): once
// this returns, the old callback is not running and is never called again. It takes effect on the
// calling thread instead of waiting for the main queue, which would deadlock a main thread that is
// itself waiting for the caller.
void StashNativeDesktop_SetEventCallback(StashNativeDesktopEventCallback callback, void *userData) {
    [[StashDesktopCore sharedInstance] setEventCallback:callback userData:userData];
}

void StashNativeDesktop_SetHostWindow(void *nativeWindowHandle) {
    NSWindow *window = (__bridge NSWindow *)nativeWindowHandle;
    StashRunOnMain(^{
        [StashDesktopCore sharedInstance].explicitHostWindow = [window isKindOfClass:[NSWindow class]] ? window : nil;
    });
}

static void StashOpen(const char *url, const char *configJson) {
    NSString *urlString = StashStringFromC(url);
    std::string json = configJson != nullptr ? configJson : "";
    StashRunOnMain(^{
        stash::desktop::SurfaceConfig config = stash::desktop::parseSurfaceConfig(json);
        [[StashDesktopCore sharedInstance] openURL:urlString config:config];
    });
}

void StashNativeDesktop_OpenCard(const char *url, const char *configJson) {
    StashOpen(url, configJson);
}

void StashNativeDesktop_OpenBrowser(const char *url) {
    NSString *urlString = StashStringFromC(url);
    StashRunOnMain(^{
        [[StashDesktopCore sharedInstance] openBrowser:urlString];
    });
}

void StashNativeDesktop_Dismiss(void) {
    StashRunOnMain(^{
        [[StashDesktopCore sharedInstance] dismiss];
    });
}

void StashNativeDesktop_ResetPresentationState(void) {
    StashRunOnMain(^{
        [[StashDesktopCore sharedInstance] resetPresentationState];
    });
}

int StashNativeDesktop_IsCurrentlyPresented(void) {
    return [[StashDesktopCore sharedInstance] isCurrentlyPresented] ? 1 : 0;
}

int StashNativeDesktop_IsPurchaseProcessing(void) {
    return [[StashDesktopCore sharedInstance] isPurchaseProcessing] ? 1 : 0;
}

void StashNativeDesktop_Prewarm(void) {
    StashRunOnMain(^{
        [[StashDesktopCore sharedInstance] prewarm];
    });
}

void StashNativeDesktop_SetInspectableWebViewsEnabled(int enabled) {
    StashRunOnMain(^{
        [StashDesktopCore sharedInstance].inspectableWebViews = enabled != 0;
    });
}

const char *StashNativeDesktop_GetVersion(void) {
    return STASH_NATIVE_DESKTOP_VERSION;
}

// The callback is cleared before this returns, as with SetEventCallback(NULL); the webviews are
// released on the main queue.
void StashNativeDesktop_Shutdown(void) {
    StashDesktopCore *core = [StashDesktopCore sharedInstance];
    uint64_t token = [core requestShutdown];
    dispatch_block_t cleanup = ^{ [core completeShutdownThrough:token]; };
    if ([NSThread isMainThread]) {
        cleanup();
    } else {
        dispatch_async(dispatch_get_main_queue(), cleanup);
    }
}

}  // extern "C"
