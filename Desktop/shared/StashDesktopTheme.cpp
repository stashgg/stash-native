#include "StashDesktopTheme.h"

#include <cstdio>

#include "StashSdkScript.h"

namespace stash {
namespace desktop {
namespace theme {

uint32_t cardBackgroundArgb(bool dark) {
    return dark ? kDarkBackgroundArgb : kLightBackgroundArgb;
}

std::string cssHex(uint32_t argb) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "#%02X%02X%02X", (argb >> 16) & 0xFF, (argb >> 8) & 0xFF, argb & 0xFF);
    return buf;
}

std::string darkCardScript(uint32_t cardArgb) {
    return std::string(STASH_SDK_DARK_CARD_SCRIPT_PREFIX) + cssHex(cardArgb) + STASH_SDK_DARK_CARD_SCRIPT_SUFFIX;
}

}  // namespace theme
}  // namespace desktop
}  // namespace stash
