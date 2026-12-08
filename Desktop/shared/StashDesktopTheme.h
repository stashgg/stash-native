// Light or dark follows the system appearance, as on mobile 3.x (which removed the custom
// background colour). The card colour behind the page and the backdrop dim are the same on both
// desktop OSes.
#ifndef STASH_DESKTOP_THEME_H
#define STASH_DESKTOP_THEME_H

#include <cstdint>
#include <string>

namespace stash {
namespace desktop {
namespace theme {

const uint32_t kDarkBackgroundArgb = 0xFF1E1E1E;
const uint32_t kLightBackgroundArgb = 0xFFFFFFFF;
// Backdrop dim, 40% black on every mode and OS.
const double kOverlayDimAlpha = 0.4;

// The colour behind the checkout while it loads and around its edges.
uint32_t cardBackgroundArgb(bool dark);

// "#RRGGBB" (upper case), alpha dropped.
std::string cssHex(uint32_t argb);

// Script that pins html/body to the card colour and dark color-scheme.
std::string darkCardScript(uint32_t cardArgb);

}  // namespace theme
}  // namespace desktop
}  // namespace stash

#endif
