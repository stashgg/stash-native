//
//  StashNativeConfigs.mm
//  StashNativeDesktop
//
//  StashNativeCardConfig (the iOS defaults) and its conversion to the shared config.
//

#import "StashNativeCardPrivate.h"

@implementation StashNativeCardConfig

- (instancetype)init {
    self = [super init];
    if (self) {
        _preferredContentWidth = stash::desktop::kDefaultContentWidth;
        _preferredContentHeight = stash::desktop::kDefaultContentHeight;
        _maximumContentHeight = stash::desktop::kDefaultMaximumContentHeight;
        _edgeMargin = stash::desktop::kDefaultEdgeMargin;
        _allowDismiss = YES;
        _autoClose = YES;
        _presentation = StashNativePresentationAttached;
    }
    return self;
}

- (id)copyWithZone:(NSZone *)zone {
    StashNativeCardConfig *copy = [[[self class] allocWithZone:zone] init];
    copy.preferredContentWidth = self.preferredContentWidth;
    copy.preferredContentHeight = self.preferredContentHeight;
    copy.maximumContentHeight = self.maximumContentHeight;
    copy.edgeMargin = self.edgeMargin;
    copy.allowDismiss = self.allowDismiss;
    copy.autoClose = self.autoClose;
    copy.presentation = self.presentation;
    return copy;
}

@end

stash::desktop::SurfaceConfig StashSurfaceConfigFromCardConfig(StashNativeCardConfig *config) {
    using namespace stash::desktop;
    SurfaceConfig c;
    if (config) {
        c.preferredContentWidth = config.preferredContentWidth;
        c.preferredContentHeight = config.preferredContentHeight;
        c.maximumContentHeight = config.maximumContentHeight;
        c.edgeMargin = config.edgeMargin;
        c.allowDismiss = config.allowDismiss;
        c.autoClose = config.autoClose;
        c.presentation = config.presentation == StashNativePresentationWindow ? Presentation::Window : Presentation::Attached;
    }
    return normalizedConfig(c);
}
