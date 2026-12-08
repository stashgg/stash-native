#!/bin/bash
# Packages the universal sample with its local UI and validation pages.
set -euo pipefail

SCRIPT_DIR="$( cd "$( dirname "${BASH_SOURCE[0]}" )" && pwd )"
DESKTOP_DIR="$( cd "$SCRIPT_DIR/.." && pwd )"
OUT_DIR="${OUT_DIR:-${HS_TEMP:-$HOME/Temp}/stash-desktop-sample}"
SCRATCH="$OUT_DIR/swift-build"
APP="$OUT_DIR/Stash Native Desktop Sample.app"
mkdir -p "$OUT_DIR"
swift build --package-path "$DESKTOP_DIR" --scratch-path "$SCRATCH" -c release \
    --arch arm64 --arch x86_64 --product StashNativeDesktopSample
BIN="$(swift build --package-path "$DESKTOP_DIR" --scratch-path "$SCRATCH" -c release \
    --arch arm64 --arch x86_64 --product StashNativeDesktopSample --show-bin-path)"
rm -rf "$APP"
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources"
cp "$BIN/StashNativeDesktopSample" "$APP/Contents/MacOS/"
cp "$SCRIPT_DIR/Sample/Info.plist" "$APP/Contents/Info.plist"
/usr/libexec/PlistBuddy -c 'Add :CFBundleExecutable string StashNativeDesktopSample' "$APP/Contents/Info.plist"
/usr/libexec/PlistBuddy -c 'Add :CFBundlePackageType string APPL' "$APP/Contents/Info.plist"
/usr/libexec/PlistBuddy -c 'Add :CFBundleIconFile string StashNative.icns' "$APP/Contents/Info.plist"
cp "$SCRIPT_DIR/Sample/StashNative.icns" "$APP/Contents/Resources/"
ditto "$DESKTOP_DIR/shared/sample-ui" "$APP/Contents/Resources/sample-ui"
ditto "$DESKTOP_DIR/shared/test-pages" "$APP/Contents/Resources/test-pages"
codesign --force --sign "${STASH_SIGN_IDENTITY:--}" "$APP"
echo "$APP"
