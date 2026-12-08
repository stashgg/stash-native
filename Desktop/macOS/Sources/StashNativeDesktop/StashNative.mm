//
//  StashNative.mm
//  StashNativeDesktop
//
//  AppKit facade: the public StashNative singleton over StashDesktopCore, and the mapping
//  from ABI event types to StashNativeDelegate.
//

#import "StashNativeCardPrivate.h"

#include <cstdlib>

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

@implementation StashNative

+ (instancetype)sharedInstance {
    static StashNative *instance = nil;
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{
        instance = [[StashNative alloc] init];
    });
    return instance;
}

+ (NSString *)getVersion {
    return @STASH_NATIVE_DESKTOP_VERSION;
}

+ (void)setInspectableWebViewsEnabled:(BOOL)enabled {
    StashRunOnMain(^{
        [StashDesktopCore sharedInstance].inspectableWebViews = enabled;
    });
}

+ (BOOL)isInspectableWebViewsEnabled {
    return [StashDesktopCore sharedInstance].inspectableWebViews;
}

- (NSWindow *)hostWindow {
    return [StashDesktopCore sharedInstance].explicitHostWindow;
}

- (void)setHostWindow:(NSWindow *)hostWindow {
    [StashDesktopCore sharedInstance].explicitHostWindow = hostWindow;
}

- (BOOL)isCurrentlyPresented {
    return [[StashDesktopCore sharedInstance] isCurrentlyPresented];
}

- (BOOL)isPurchaseProcessing {
    return [[StashDesktopCore sharedInstance] isPurchaseProcessing];
}

- (void)openCardWithURL:(NSString *)url config:(StashNativeCardConfig *)config {
    // Copied and normalized here, at the opening boundary, as on iOS.
    stash::desktop::SurfaceConfig surface = StashSurfaceConfigFromCardConfig(config);
    NSString *urlCopy = [url copy];
    StashRunOnMain(^{
        [[StashDesktopCore sharedInstance] openURL:urlCopy ?: @"" config:surface];
    });
}

- (void)openCardWithURL:(NSString *)url configJSON:(NSString *)configJSON {
    std::string json = configJSON.UTF8String ?: "";
    NSString *urlCopy = [url copy];
    StashRunOnMain(^{
        stash::desktop::SurfaceConfig surface = stash::desktop::parseSurfaceConfig(json);
        [[StashDesktopCore sharedInstance] openURL:urlCopy ?: @"" config:surface];
    });
}

- (void)dismiss {
    StashRunOnMain(^{
        [[StashDesktopCore sharedInstance] dismiss];
    });
}

- (void)resetPresentationState {
    StashRunOnMain(^{
        [[StashDesktopCore sharedInstance] resetPresentationState];
    });
}

- (void)openBrowserWithURL:(NSString *)url {
    NSString *urlCopy = [url copy];
    StashRunOnMain(^{
        [[StashDesktopCore sharedInstance] openBrowser:urlCopy ?: @""];
    });
}

- (void)prewarm {
    StashRunOnMain(^{
        [[StashDesktopCore sharedInstance] prewarm];
    });
}

- (void)shutdown {
    StashNativeDesktop_Shutdown();
}

@end

@implementation StashNative (Internal)

// Always on the main thread (the core dispatches asynchronously, as iOS does for its delegate).
- (void)deliverEventType:(NSString *)type payload:(NSString *)payload {
    id<StashNativeDelegate> delegate = self.delegate;
    if (!delegate) {
        return;
    }
    if ([type isEqualToString:@STASH_NATIVE_DESKTOP_EVENT_PAYMENT_SUCCESS]) {
        if ([delegate respondsToSelector:@selector(stashNativeDidCompletePaymentWithOrder:)]) {
            [delegate stashNativeDidCompletePaymentWithOrder:payload.length > 0 ? payload : nil];
        }
    } else if ([type isEqualToString:@STASH_NATIVE_DESKTOP_EVENT_PAYMENT_FAILURE]) {
        if ([delegate respondsToSelector:@selector(stashNativeDidFailPayment)]) {
            [delegate stashNativeDidFailPayment];
        }
    } else if ([type isEqualToString:@STASH_NATIVE_DESKTOP_EVENT_CARD_DISMISSED]) {
        if ([delegate respondsToSelector:@selector(stashNativeDidDismissCard)]) {
            [delegate stashNativeDidDismissCard];
        }
    } else if ([type isEqualToString:@STASH_NATIVE_DESKTOP_EVENT_PAGE_LOADED]) {
        if ([delegate respondsToSelector:@selector(stashNativeDidLoadPage:)]) {
            [delegate stashNativeDidLoadPage:std::strtod(payload.UTF8String ?: "0", nullptr)];
        }
    } else if ([type isEqualToString:@STASH_NATIVE_DESKTOP_EVENT_NETWORK_ERROR]) {
        if ([delegate respondsToSelector:@selector(stashNativeDidEncounterNetworkError)]) {
            [delegate stashNativeDidEncounterNetworkError];
        }
    } else if ([type isEqualToString:@STASH_NATIVE_DESKTOP_EVENT_EXTERNAL_PAYMENT]) {
        if ([delegate respondsToSelector:@selector(stashNativeDidRequestExternalPaymentWithURL:)]) {
            [delegate stashNativeDidRequestExternalPaymentWithURL:payload];
        }
    }
    // The diagnostics have no delegate method; they reach the C ABI callback only. The page's
    // lock() is observable through isPurchaseProcessing.
}

@end
