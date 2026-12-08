// Single source of the desktop host version. Returned by StashNativeDesktop_GetVersion() on
// both OSes and by the facades' getVersion. It is the stash-native version: every release sets it
// with SDK_VERSION and getVersion. The numeric parts are for the Windows version resources; the
// shared tests check that they spell the string.
#ifndef STASH_NATIVE_DESKTOP_VERSION_H
#define STASH_NATIVE_DESKTOP_VERSION_H

#define STASH_NATIVE_DESKTOP_VERSION "3.1.0"
#define STASH_NATIVE_DESKTOP_VERSION_MAJOR 3
#define STASH_NATIVE_DESKTOP_VERSION_MINOR 1
#define STASH_NATIVE_DESKTOP_VERSION_PATCH 0

#endif
