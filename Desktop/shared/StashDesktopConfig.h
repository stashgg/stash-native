// Card config of the desktop hosts and the card geometry. Pure C++, unit-tested.
//
// The fields and defaults are the mobile 3.x card's (StashNativeCardConfig on iOS, CardConfig on
// Android): preferredContentWidth and preferredContentHeight (the resting size),
// maximumContentHeight (the expanded height, 0 for all available height), edgeMargin, allowDismiss
// and autoClose. Desktop adds presentation (attached or window) and the debug-only allowFileUrls.
// A config is normalized when a card opens, as on mobile: a dimension that is not a finite
// positive number, a maximum or margin that is not finite and non-negative, takes its default.
// The wrapper JSON uses the same names; unknown keys are ignored, and anything that is not one
// complete JSON object yields all defaults.
#ifndef STASH_DESKTOP_CONFIG_H
#define STASH_DESKTOP_CONFIG_H

#include <string>

namespace stash {
namespace desktop {

enum class Presentation { Attached, Window };

const double kDefaultContentWidth = 400;
const double kDefaultContentHeight = 560;
const double kDefaultMaximumContentHeight = 720;
const double kDefaultEdgeMargin = 16;

struct SurfaceConfig {
    // Points (macOS) or DIPs (Windows) of web content.
    double preferredContentWidth = kDefaultContentWidth;
    double preferredContentHeight = kDefaultContentHeight;
    double maximumContentHeight = kDefaultMaximumContentHeight;
    double edgeMargin = kDefaultEdgeMargin;
    // When false the player's dismiss paths (Esc, a click on the backdrop, the standalone window's
    // close button) are refused; the page's window.close and the host's Dismiss still close.
    bool allowDismiss = true;
    bool autoClose = true;

    // Desktop only. Attached draws the card over the host window; window opens its own window
    // (no host window, or the editor's play mode).
    Presentation presentation = Presentation::Attached;
    // Debug only: lets file:// test pages load. Never set it in a shipped game.
    bool allowFileUrls = false;
};

// The mobile normalization: invalid values take their defaults.
SurfaceConfig normalizedConfig(const SurfaceConfig &config);

// Parses and normalizes the wrapper JSON. NULL, empty or malformed JSON yields the defaults.
SurfaceConfig parseSurfaceConfig(const std::string &json);

// The card never shrinks below this, even in a tiny host window.
const double kMinCardWidth = 200;
const double kMinCardHeight = 240;

struct CardGeometry {
    double width;
    double restingHeight;
    double expandedHeight;
};

// Available space wins, as on mobile. The host's content size minus the edge margin on each side is
// what is available (never below the minimum card size). The width is the preferred width within
// it. The expanded height is the maximum (or everything available when the maximum is 0) within
// it, and the resting height is the preferred height, limited by the expanded height. A host size
// <= 0 means no host: the preferred size, with an expanded height of the maximum (the preferred
// height when the maximum is 0).
CardGeometry resolveCardGeometry(const SurfaceConfig &config, double hostWidth, double hostHeight);

// Load-failure policy shared by both hosts (same policy as the mobile SDKs).
const double kStallRetrySeconds = 1.25;
const int kMaxStallReloads = 2;
const double kNetworkDeadlineSeconds = 15.0;

}  // namespace desktop
}  // namespace stash

#endif
