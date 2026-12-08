#include "StashDesktopConfig.h"

#include <algorithm>
#include <cmath>

#include "StashDesktopJson.h"

namespace stash {
namespace desktop {

namespace {

double finitePositive(double value, double fallback) {
    return std::isfinite(value) && value > 0 ? value : fallback;
}

double finiteNonNegative(double value, double fallback) {
    return std::isfinite(value) && value >= 0 ? value : fallback;
}

}  // namespace

SurfaceConfig normalizedConfig(const SurfaceConfig &config) {
    SurfaceConfig c = config;
    c.preferredContentWidth = finitePositive(c.preferredContentWidth, kDefaultContentWidth);
    c.preferredContentHeight = finitePositive(c.preferredContentHeight, kDefaultContentHeight);
    c.maximumContentHeight = finiteNonNegative(c.maximumContentHeight, kDefaultMaximumContentHeight);
    c.edgeMargin = finiteNonNegative(c.edgeMargin, kDefaultEdgeMargin);
    return c;
}

SurfaceConfig parseSurfaceConfig(const std::string &text) {
    SurfaceConfig c;
    if (!json::isObject(text)) {
        return c;
    }
    // A missing key reads as NaN, which normalization turns into the default.
    const double missing = std::nan("");
    c.preferredContentWidth = json::getNumber(text, "preferredContentWidth", missing);
    c.preferredContentHeight = json::getNumber(text, "preferredContentHeight", missing);
    c.maximumContentHeight = json::getNumber(text, "maximumContentHeight", missing);
    c.edgeMargin = json::getNumber(text, "edgeMargin", missing);
    c.allowDismiss = json::getBool(text, "allowDismiss", true);
    c.autoClose = json::getBool(text, "autoClose", true);
    c.presentation = json::getString(text, "presentation", "attached") == "window" ? Presentation::Window
                                                                                 : Presentation::Attached;
    c.allowFileUrls = json::getBool(text, "allowFileUrls", false);
    return normalizedConfig(c);
}

CardGeometry resolveCardGeometry(const SurfaceConfig &raw, double hostWidth, double hostHeight) {
    SurfaceConfig config = normalizedConfig(raw);
    CardGeometry g;
    if (!(hostWidth > 0) || !(hostHeight > 0)) {
        g.width = config.preferredContentWidth;
        g.expandedHeight = config.maximumContentHeight > 0 ? config.maximumContentHeight : config.preferredContentHeight;
        g.restingHeight = std::min(config.preferredContentHeight, g.expandedHeight);
        return g;
    }
    double availableWidth = std::max(hostWidth - 2 * config.edgeMargin, kMinCardWidth);
    double availableHeight = std::max(hostHeight - 2 * config.edgeMargin, kMinCardHeight);
    g.width = std::min(config.preferredContentWidth, availableWidth);
    double maximum = config.maximumContentHeight > 0 ? config.maximumContentHeight : availableHeight;
    g.expandedHeight = std::min(maximum, availableHeight);
    g.restingHeight = std::min(config.preferredContentHeight, g.expandedHeight);
    return g;
}

}  // namespace desktop
}  // namespace stash
