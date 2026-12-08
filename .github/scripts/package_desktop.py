"""Package the built desktop library and public headers for a native SDK release."""

import argparse
from pathlib import Path
import re
import zipfile


def package(source, build, output, platform, arch, version):
    header = source / "Desktop/include/StashNativeDesktopVersion.h"
    match = re.search(r'^#define STASH_NATIVE_DESKTOP_VERSION\s+"([^"]+)"', header.read_text(), re.M)
    if not match or match[1] != version:
        raise ValueError("Desktop SDK version does not match the release")
    files = {
        "include/StashNativeDesktop.h": source / "Desktop/include/StashNativeDesktop.h",
        "include/StashNativeDesktopVersion.h": header,
    }
    if platform == "macos":
        if arch != "universal":
            raise ValueError("macOS releases require a universal bundle")
        files["StashNativeDesktop.bundle"] = build / "StashNativeDesktop.bundle"
    elif platform == "windows":
        if arch not in ("x64", "arm64"):
            raise ValueError("Windows releases require x64 or arm64")
        files.update({
            "StashNativeDesktop.dll": build / "Release/StashNativeDesktop.dll",
            "StashNativeDesktop.lib": build / "Release/StashNativeDesktop.lib",
            "include/StashNative.hpp": source / "Desktop/Windows/include/StashNative.hpp",
        })
    else:
        raise ValueError("Unsupported desktop platform")
    for file in files.values():
        if not file.is_file() or file.stat().st_size == 0:
            raise ValueError(f"Missing or empty release input: {file}")
    output.mkdir(parents=True, exist_ok=True)
    archive = output / f"StashNativeDesktop-{platform}-{arch}-{version}.zip"
    if archive.exists():
        raise ValueError(f"Release archive already exists: {archive}")
    with zipfile.ZipFile(archive, "x", compression=zipfile.ZIP_DEFLATED) as zipped:
        for name, file in sorted(files.items()):
            zipped.write(file, name)
    return archive


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=Path(__file__).resolve().parents[2])
    parser.add_argument("--build", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--platform", choices=("macos", "windows"), required=True)
    parser.add_argument("--arch", choices=("universal", "x64", "arm64"), required=True)
    parser.add_argument("--version", required=True)
    args = parser.parse_args()
    print(package(args.source, args.build, args.output, args.platform, args.arch, args.version))
