//
//  StashNative.h
//  StashNativeDesktop
//
//  Stash Native for macOS: the checkout card over the game's window, named like the iOS SDK.
//  StashNative opens a card or the system browser; StashNativeDelegate receives the same events
//  as on iOS; StashNativeCardConfig has the mobile card's fields and defaults.
//

#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>

NS_ASSUME_NONNULL_BEGIN

/** Desktop only: how the card is shown. */
typedef NS_ENUM(NSInteger, StashNativePresentation) {
    /** A card over the host window, on a dimmed backdrop. */
    StashNativePresentationAttached = 0,
    /** A window of its own, for an app without a suitable host window (an editor's play mode). */
    StashNativePresentationWindow = 1,
};

/** Responsive card. Defaults: 400 x 560 content, 16 margin, 720 maximum content height.
 * Dimensions are points of web content. Preferred height is the resting height, limited by the
 * maximum and the available space; available space wins over every value. Copied and normalized
 * when the card opens: a value that is not a finite positive number (finite and non-negative for
 * the maximum and the margin) takes its default.
 */
@interface StashNativeCardConfig : NSObject <NSCopying>
@property (nonatomic) CGFloat preferredContentWidth;
@property (nonatomic) CGFloat preferredContentHeight;
/** The expanded height (the page's expand()). Zero uses all available height. */
@property (nonatomic) CGFloat maximumContentHeight;
/** Space kept between the card and the edges of the host window. */
@property (nonatomic) CGFloat edgeMargin;
/** Allows user dismissal (Esc, a click on the backdrop). Page close, payment callbacks, and native dismiss are independent. */
@property (nonatomic) BOOL allowDismiss;
@property (nonatomic) BOOL autoClose;
/** Desktop only. Default StashNativePresentationAttached. */
@property (nonatomic) StashNativePresentation presentation;
@end

/** Events of one checkout, delivered on the main thread after the callback that produced them. */
@protocol StashNativeDelegate <NSObject>

@optional

/**
 * Called when a payment completes successfully. With autoClose on, the card closes before this
 * callback is invoked, so a new presentation can open from it.
 *
 * @param order Optional string from \c window.stash_sdk.onPaymentSuccess(order) (plain or JSON
 *     string). \c nil when the page omits the argument or passes an empty string.
 */
- (void)stashNativeDidCompletePaymentWithOrder:(nullable NSString *)order
    NS_SWIFT_NAME(stashNativeDidCompletePayment(withOrder:));

/** Called when a payment fails. With autoClose on, the card closes before this callback is invoked. */
- (void)stashNativeDidFailPayment;

/**
 * Called after checkout card dismissal by the player (Esc, a click on the backdrop, the standalone
 * window's close button), page window.close() outside processing, dismiss, or the host window
 * closing. Payment auto-close, network error, and browser handoff do not emit it.
 */
- (void)stashNativeDidDismissCard;

/**
 * Called when the checkout page finishes loading.
 * @param loadTimeMs The page load time in milliseconds
 */
- (void)stashNativeDidLoadPage:(double)loadTimeMs;

/**
 * Called when checkout ends because of a network error: no connection, a failed initial response,
 * the 15-second response deadline, a connection failure after the page loaded, or a web-content
 * process death the one automatic reload could not recover from. The card is dismissed before
 * this callback is invoked and \c stashNativeDidDismissCard is not emitted.
 */
- (void)stashNativeDidEncounterNetworkError;

/**
 * Called when the checkout page calls \c window.stash_sdk.externalBrowser(url, {keepOpen}). The \c url
 * string includes the theme query parameter. By default the SDK closes the checkout without invoking
 * \c stashNativeDidDismissCard, then opens the URL in the system browser. With \c keepOpen the browser
 * opens and the card stays open for the player's return; this callback is then informational and the
 * card ends with its own events. Desktop does not report the browser closing.
 */
- (void)stashNativeDidRequestExternalPaymentWithURL:(NSString *)url
    NS_SWIFT_NAME(stashNativeDidRequestExternalPayment(with:));

@end

/** One active checkout per app. Callbacks use the main thread. Opening calls may run on any
 * thread and are marshaled to main.
 *
 * @code
 * StashNative *stash = [StashNative sharedInstance];
 * stash.delegate = self;
 * [stash openCardWithURL:@"https://your-checkout-url" config:nil];
 * @endcode
 *
 * target=_blank, window.open and openLink open the system browser and the checkout stays
 * presented. A non-web URL from the page goes to the OS as a deeplink.
 * Full guide: docs/architecture/desktop-macos.md in the stash-native repository.
 */
@interface StashNative : NSObject
/** Register, inspect, replace, or clear the delegate on main. The SDK does not retain it. */
#if __has_feature(objc_arc)
@property (nonatomic, weak, nullable) id<StashNativeDelegate> delegate;
#else
@property (nonatomic, assign, nullable) id<StashNativeDelegate> delegate;
#endif
/** Desktop only: the window the card is shown over. When nil, the key window, then the main window. */
@property (nonatomic, weak, nullable) NSWindow *hostWindow;
/** Query presentation and processing state on the main thread; the state is owned there. */
@property (nonatomic, readonly) BOOL isCurrentlyPresented;
/** YES while the page holds the card with lock(): the player cannot close it. */
@property (nonatomic, readonly) BOOL isPurchaseProcessing;
+ (instancetype)sharedInstance;
/** The SDK version string, for example "3.1.0". Matches the iOS and Android getVersion(). */
+ (NSString *)getVersion;
/** Safari Web Inspector for the checkout webviews (macOS 13.3+). Debug and QA builds only. */
+ (void)setInspectableWebViewsEnabled:(BOOL)enabled;
+ (BOOL)isInspectableWebViewsEnabled;
/** Opens the checkout card over the host window. Invalid or busy opens are ignored. */
- (void)openCardWithURL:(NSString *)url config:(nullable StashNativeCardConfig *)config
    NS_SWIFT_NAME(openCard(withURL:config:));
/** For engine wrappers: the config as the C ABI's JSON (keys in StashNativeDesktop.h). nil or empty for defaults. */
- (void)openCardWithURL:(NSString *)url configJSON:(nullable NSString *)configJSON
    NS_SWIFT_NAME(openCard(withURL:configJSON:));
/** Opens the URL in the system browser. Desktop has no browser-closed callback. */
- (void)openBrowserWithURL:(NSString *)url NS_SWIFT_NAME(openBrowser(withURL:));
/** Programmatic dismissal remains available while the page's lock prevents user dismissal. Emits \c stashNativeDidDismissCard. */
- (void)dismiss;
/** Immediately tears down the session without delegate callbacks; keeps the delegate registration. */
- (void)resetPresentationState;
/** Desktop only: creates the web content processes and a hidden webview so the first checkout opens instantly. */
- (void)prewarm;
/** Desktop only: releases the prewarmed webview and any checkout without callbacks. Call when the app quits. */
- (void)shutdown;
@end

NS_ASSUME_NONNULL_END
