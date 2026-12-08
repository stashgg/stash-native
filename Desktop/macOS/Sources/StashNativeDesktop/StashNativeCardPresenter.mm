//
//  StashNativeCardPresenter.mm
//  StashNativeDesktop
//
//  AppKit surface: a dimmed backdrop over the host window's content with the card on it. The card
//  is the web content with rounded corners, at the resting or expanded height from the shared
//  geometry, with a spinner until the page loads. Esc and a click on the backdrop ask the session
//  to dismiss. Or a standalone window, for an app without a suitable host window.
//

#import "StashNativeCardPrivate.h"

#import <QuartzCore/QuartzCore.h>

#include <cmath>

#include "StashDesktopTheme.h"

static const CGFloat kCardCornerRadius = 14.0;
static const CGFloat kSpinnerSize = 32.0;
static const NSTimeInterval kEntranceDuration = 0.22;
static const NSTimeInterval kExitDuration = 0.16;
static const NSTimeInterval kResizeDuration = 0.25;
static const unsigned short kEscapeKeyCode = 53;

static NSColor *StashColorFromArgb(uint32_t argb) {
    return [NSColor colorWithSRGBRed:((argb >> 16) & 0xFF) / 255.0
                               green:((argb >> 8) & 0xFF) / 255.0
                                blue:(argb & 0xFF) / 255.0
                               alpha:((argb >> 24) & 0xFF) / 255.0];
}

// The responder to give focus back to. While a text field is being edited, the window's shared
// field editor is first responder; it leaves the window when focus moves, so the field is kept.
static NSResponder *StashFocusOwner(NSResponder *responder) {
    if ([responder isKindOfClass:[NSTextView class]] && ((NSTextView *)responder).isFieldEditor &&
        [(id)((NSTextView *)responder).delegate isKindOfClass:[NSView class]]) {
        return (NSResponder *)((NSTextView *)responder).delegate;
    }
    return responder;
}

static BOOL StashReduceMotion(void) {
    return NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion;
}

@interface StashBackdropView : NSView
@property (nonatomic, weak) StashDesktopCore *core;
@end

@implementation StashBackdropView

- (void)mouseDown:(NSEvent *)event {
    (void)event;
    [self.core requestUserDismiss];
}

@end

// Swallows clicks on the card's own background so they never fall through to the backdrop.
@interface StashCardView : NSView
@end

@implementation StashCardView

- (void)mouseDown:(NSEvent *)event {
    (void)event;
}

@end

@implementation StashNativeCardPresenter {
    __weak StashDesktopCore *_core;
    NSWindow *_hostWindow;
    NSWindow *_standaloneWindow;
    StashBackdropView *_backdrop;
    StashCardView *_card;
    NSProgressIndicator *_spinner;
    WKWebView *_webView;
    id _escapeMonitor;
    id _resizeObserver;
    id _hostCloseObserver;
    stash::desktop::SurfaceConfig _config;
    BOOL _dark;
    BOOL _expanded;
    // Where keyboard focus was before the card took it, given back when the card closes.
    __weak NSResponder *_previousResponder;
    __weak NSWindow *_previousKeyWindow;
}

- (instancetype)initWithCore:(StashDesktopCore *)core {
    self = [super init];
    if (self) {
        _core = core;
    }
    return self;
}

- (BOOL)isLive {
    return _backdrop.superview != nil || (_standaloneWindow != nil && _standaloneWindow.isVisible);
}

- (NSWindow *)sheetWindow {
    return _standaloneWindow ?: _hostWindow;
}

#pragma mark - Layout

- (NSSize)cardSizeForAvailableSize:(NSSize)available {
    stash::desktop::CardGeometry g = stash::desktop::resolveCardGeometry(_config, available.width, available.height);
    return NSMakeSize(std::floor(g.width), std::floor(_expanded ? g.expandedHeight : g.restingHeight));
}

- (NSRect)cardFrameForBounds:(NSRect)bounds {
    NSSize size = [self cardSizeForAvailableSize:bounds.size];
    return NSMakeRect(std::floor((bounds.size.width - size.width) / 2.0), std::floor((bounds.size.height - size.height) / 2.0),
                      size.width, size.height);
}

- (void)layoutCard {
    if (!_backdrop || !_card) {
        return;
    }
    _card.frame = [self cardFrameForBounds:_backdrop.bounds];
}

// The standalone window's content size: the card within the screen's visible frame.
- (NSRect)standaloneFrameCenteredOn:(NSPoint)center screen:(NSScreen *)screen {
    NSRect visible = (screen ?: NSScreen.mainScreen).visibleFrame;
    NSRect available = [NSWindow contentRectForFrameRect:visible styleMask:_standaloneWindow.styleMask];
    NSSize size = [self cardSizeForAvailableSize:available.size];
    NSRect content = NSMakeRect(0, 0, size.width, size.height);
    NSRect frame = [NSWindow frameRectForContentRect:content styleMask:_standaloneWindow.styleMask];
    frame.origin = NSMakePoint(std::floor(center.x - frame.size.width / 2.0), std::floor(center.y - frame.size.height / 2.0));
    // Keep it on screen when it grows.
    frame.origin.x = std::max(NSMinX(visible), std::min(frame.origin.x, NSMaxX(visible) - frame.size.width));
    frame.origin.y = std::max(NSMinY(visible), std::min(frame.origin.y, NSMaxY(visible) - frame.size.height));
    return frame;
}

- (void)setExpanded:(BOOL)expanded animated:(BOOL)animated {
    if (_expanded == expanded) {
        return;
    }
    _expanded = expanded;
    BOOL animate = animated && !StashReduceMotion();
    if (_card && _backdrop) {
        NSRect target = [self cardFrameForBounds:_backdrop.bounds];
        if (!animate) {
            _card.frame = target;
            return;
        }
        StashCardView *card = _card;
        [NSAnimationContext runAnimationGroup:^(NSAnimationContext *ctx) {
            ctx.duration = kResizeDuration;
            ctx.timingFunction = [CAMediaTimingFunction functionWithName:kCAMediaTimingFunctionEaseInEaseOut];
            card.animator.frame = target;
        }];
    } else if (_standaloneWindow) {
        NSRect current = _standaloneWindow.frame;
        NSRect target = [self standaloneFrameCenteredOn:NSMakePoint(NSMidX(current), NSMidY(current)) screen:_standaloneWindow.screen];
        [_standaloneWindow setFrame:target display:YES animate:animate];
    }
}

#pragma mark - Chrome

// Esc dismisses only from the presenting window itself, and not while a JavaScript panel sheet
// is attached to it (the sheet owns Esc then). Other windows of the app keep their own Esc.
- (void)installEscapeMonitor {
    __weak StashNativeCardPresenter *weakSelf = self;
    _escapeMonitor = [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown handler:^NSEvent *(NSEvent *event) {
        StashNativeCardPresenter *strongSelf = weakSelf;
        if (event.keyCode != kEscapeKeyCode || !strongSelf || !strongSelf.isLive) {
            return event;
        }
        NSWindow *presenting = strongSelf.sheetWindow;
        if (!presenting || event.window != presenting || presenting.attachedSheet != nil) {
            return event;
        }
        [strongSelf->_core requestUserDismiss];
        return nil;
    }];
}

- (void)buildSpinner {
    _spinner = [[NSProgressIndicator alloc] initWithFrame:NSMakeRect(0, 0, kSpinnerSize, kSpinnerSize)];
    _spinner.style = NSProgressIndicatorStyleSpinning;
    _spinner.displayedWhenStopped = NO;
    _spinner.controlSize = NSControlSizeRegular;
    _spinner.autoresizingMask = NSViewMinXMargin | NSViewMaxXMargin | NSViewMinYMargin | NSViewMaxYMargin;
    if (_dark) {
        _spinner.appearance = [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    }
}

- (void)centerSpinnerIn:(NSView *)view {
    _spinner.frame = NSMakeRect(std::floor((view.bounds.size.width - kSpinnerSize) / 2.0),
                                std::floor((view.bounds.size.height - kSpinnerSize) / 2.0), kSpinnerSize, kSpinnerSize);
}

#pragma mark - Presentation

- (BOOL)presentWebView:(WKWebView *)webView
            hostWindow:(NSWindow *)hostWindow
                config:(const stash::desktop::SurfaceConfig &)config
        cardColorArgb:(uint32_t)cardArgb {
    [self teardown];
    NSView *content = hostWindow.contentView;
    if (!content) {
        return NO;
    }
    _config = config;
    _dark = cardArgb == stash::desktop::theme::kDarkBackgroundArgb;
    _expanded = NO;
    _hostWindow = hostWindow;
    _webView = webView;
    _previousResponder = StashFocusOwner(hostWindow.firstResponder);

    _backdrop = [[StashBackdropView alloc] initWithFrame:content.bounds];
    _backdrop.core = _core;
    _backdrop.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    _backdrop.wantsLayer = YES;
    _backdrop.layer.backgroundColor = [NSColor colorWithWhite:0.0 alpha:stash::desktop::theme::kOverlayDimAlpha].CGColor;
    _backdrop.alphaValue = 0.0;
    _backdrop.postsFrameChangedNotifications = YES;

    NSRect cardFrame = [self cardFrameForBounds:content.bounds];
    _card = [[StashCardView alloc] initWithFrame:cardFrame];
    _card.wantsLayer = YES;
    _card.layer.backgroundColor = StashColorFromArgb(cardArgb).CGColor;
    _card.layer.cornerRadius = kCardCornerRadius;
    _card.layer.cornerCurve = kCACornerCurveContinuous;
    _card.layer.masksToBounds = YES;
    _card.layer.borderWidth = 1.0;
    _card.layer.borderColor = [NSColor colorWithWhite:_dark ? 1.0 : 0.0 alpha:0.14].CGColor;

    // The webview is the whole card and follows it through every resize, so the page, its form
    // state and the selected height survive expand, collapse and host resizes.
    webView.frame = NSMakeRect(0, 0, cardFrame.size.width, cardFrame.size.height);
    webView.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    [_card addSubview:webView];

    [self buildSpinner];
    [self centerSpinnerIn:_card];
    [_card addSubview:_spinner];
    [_spinner startAnimation:nil];

    [_backdrop addSubview:_card];
    [content addSubview:_backdrop];

    __weak StashNativeCardPresenter *weakSelf = self;
    _resizeObserver = [[NSNotificationCenter defaultCenter] addObserverForName:NSViewFrameDidChangeNotification
                                                                        object:_backdrop
                                                                         queue:[NSOperationQueue mainQueue]
                                                                    usingBlock:^(NSNotification *note) {
        (void)note;
        [weakSelf layoutCard];
    }];
    // The overlay lives in the host's content view: when that window closes the presentation
    // is gone, and the session has to know or every later open would be refused as "presented".
    _hostCloseObserver = [[NSNotificationCenter defaultCenter] addObserverForName:NSWindowWillCloseNotification
                                                                           object:hostWindow
                                                                            queue:[NSOperationQueue mainQueue]
                                                                       usingBlock:^(NSNotification *note) {
        (void)note;
        StashNativeCardPresenter *strongSelf = weakSelf;
        if (strongSelf) {
            [strongSelf->_core hostWindowWillClose];
        }
    }];

    // Entrance: fade the backdrop, slide the card up into place.
    StashBackdropView *backdrop = _backdrop;
    StashCardView *card = _card;
    if (StashReduceMotion()) {
        backdrop.alphaValue = 1.0;
    } else {
        NSRect start = cardFrame;
        start.origin.y -= 18.0;
        card.frame = start;
        [NSAnimationContext runAnimationGroup:^(NSAnimationContext *ctx) {
            ctx.duration = kEntranceDuration;
            ctx.timingFunction = [CAMediaTimingFunction functionWithName:kCAMediaTimingFunctionEaseOut];
            backdrop.animator.alphaValue = 1.0;
            card.animator.frame = cardFrame;
        }];
    }

    [self installEscapeMonitor];
    [hostWindow makeFirstResponder:webView];
    return YES;
}

- (void)presentWebView:(WKWebView *)webView
   standaloneWithConfig:(const stash::desktop::SurfaceConfig &)config
        cardColorArgb:(uint32_t)cardArgb {
    [self teardown];
    _config = config;
    _dark = cardArgb == stash::desktop::theme::kDarkBackgroundArgb;
    _expanded = NO;
    _webView = webView;
    _previousKeyWindow = NSApp.keyWindow;

    NSWindowStyleMask styleMask = NSWindowStyleMaskTitled;
    if (config.allowDismiss) {
        styleMask |= NSWindowStyleMaskClosable;
    }
    NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, config.preferredContentWidth, config.preferredContentHeight)
                                                   styleMask:styleMask
                                                     backing:NSBackingStoreBuffered
                                                       defer:NO];
    window.title = @"Stash Checkout";
    window.releasedWhenClosed = NO;
    window.delegate = self;
    window.backgroundColor = StashColorFromArgb(cardArgb);
    _standaloneWindow = window;
    NSScreen *screen = NSScreen.mainScreen;
    NSRect visible = screen.visibleFrame;
    [window setFrame:[self standaloneFrameCenteredOn:NSMakePoint(NSMidX(visible), NSMidY(visible)) screen:screen] display:NO];

    NSView *content = window.contentView;
    webView.frame = content.bounds;
    webView.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    [content addSubview:webView];

    [self buildSpinner];
    [self centerSpinnerIn:content];
    [content addSubview:_spinner];
    [_spinner startAnimation:nil];

    [window makeKeyAndOrderFront:nil];
    [window makeFirstResponder:webView];
    [self installEscapeMonitor];
}

- (void)pageURLChanged:(NSURL *)url {
    if (!_standaloneWindow) {
        return;
    }
    NSString *host = [url.scheme.lowercaseString isEqualToString:@"https"] ? url.host : nil;
    _standaloneWindow.title = host.length > 0 ? host : @"Stash Checkout";
}

- (void)setLoading:(BOOL)loading {
    if (loading) {
        [_spinner startAnimation:nil];
    } else {
        [_spinner stopAnimation:nil];
    }
}

// Gives keyboard focus back to the game once the card is gone: to the responder that had it, when
// it is still in the host window, otherwise to the host's content view. Without this the window
// itself keeps focus and the game stops receiving key events.
- (void)restoreFocus {
    NSWindow *host = _hostWindow;
    NSResponder *previous = _previousResponder;
    _previousResponder = nil;
    if (host) {
        BOOL stillThere = previous == host ||
                          ([previous isKindOfClass:[NSView class]] && ((NSView *)previous).window == host);
        if (!stillThere || ![host makeFirstResponder:previous]) {
            [host makeFirstResponder:host.contentView];
        }
    }
    NSWindow *previousKey = _previousKeyWindow;
    _previousKeyWindow = nil;
    if (previousKey.isVisible) {
        [previousKey makeKeyWindow];
    }
}

- (void)teardown {
    if (_escapeMonitor) {
        [NSEvent removeMonitor:_escapeMonitor];
        _escapeMonitor = nil;
    }
    if (_resizeObserver) {
        [[NSNotificationCenter defaultCenter] removeObserver:_resizeObserver];
        _resizeObserver = nil;
    }
    if (_hostCloseObserver) {
        [[NSNotificationCenter defaultCenter] removeObserver:_hostCloseObserver];
        _hostCloseObserver = nil;
    }
    [_spinner stopAnimation:nil];
    [_webView removeFromSuperview];
    _webView = nil;
    _spinner = nil;

    if (_backdrop) {
        StashBackdropView *backdrop = _backdrop;
        _backdrop = nil;
        _card = nil;
        if (!StashReduceMotion()) {
            [NSAnimationContext runAnimationGroup:^(NSAnimationContext *ctx) {
                ctx.duration = kExitDuration;
                backdrop.animator.alphaValue = 0.0;
            } completionHandler:^{
                [backdrop removeFromSuperview];
            }];
        }
        // isLive must be false immediately, not after the fade.
        [backdrop removeFromSuperview];
    }
    if (_standaloneWindow) {
        NSWindow *window = _standaloneWindow;
        _standaloneWindow = nil;
        window.delegate = nil;
        [window close];
    }
    [self restoreFocus];
    _hostWindow = nil;
    _expanded = NO;
}

#pragma mark - NSWindowDelegate (standalone)

- (BOOL)windowShouldClose:(NSWindow *)sender {
    if (sender == _standaloneWindow) {
        // The session decides; teardown closes the window when it agrees.
        [_core requestUserDismiss];
        return NO;
    }
    return YES;
}

@end
