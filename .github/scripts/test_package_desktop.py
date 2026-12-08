import os
from pathlib import Path
import tempfile
import unittest
import zipfile

from package_desktop import package


class PackageDesktopTests(unittest.TestCase):
    def setUp(self):
        root = Path(os.environ.get("HS_TEMP", Path.home() / "Temp"))
        root.mkdir(parents=True, exist_ok=True)
        temporary = tempfile.TemporaryDirectory(dir=root, prefix="desktop-package-")
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.source = self.root / "source"
        self.build = self.root / "build"
        self.output = self.root / "output"
        for name in ("Desktop/include/StashNativeDesktop.h", "Desktop/Windows/include/StashNative.hpp"):
            self.write(self.source / name, b"public header")
        self.write(self.source / "Desktop/include/StashNativeDesktopVersion.h",
                   b'#define STASH_NATIVE_DESKTOP_VERSION "3.2.0"\n')

    def write(self, path, data):
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)

    def test_windows_package_contains_matching_library_and_headers(self):
        for arch in ("x64", "arm64"):
            with self.subTest(arch=arch):
                self.write(self.build / "Release/StashNativeDesktop.dll", arch.encode())
                self.write(self.build / "Release/StashNativeDesktop.lib", b"import library")
                archive = package(self.source, self.build, self.output, "windows", arch, "3.2.0")
                self.assertEqual(archive.name, f"StashNativeDesktop-windows-{arch}-3.2.0.zip")
                with zipfile.ZipFile(archive) as zipped:
                    self.assertEqual(zipped.read("StashNativeDesktop.dll"), arch.encode())
                    self.assertEqual(set(zipped.namelist()), {
                        "StashNativeDesktop.dll", "StashNativeDesktop.lib", "include/StashNative.hpp",
                        "include/StashNativeDesktop.h", "include/StashNativeDesktopVersion.h",
                    })

    def test_macos_package_preserves_bundle_permissions(self):
        bundle = self.build / "StashNativeDesktop.bundle"
        self.write(bundle, b"universal Mach-O")
        bundle.chmod(0o755)
        archive = package(self.source, self.build, self.output, "macos", "universal", "3.2.0")
        with zipfile.ZipFile(archive) as zipped:
            self.assertEqual(zipped.read("StashNativeDesktop.bundle"), b"universal Mach-O")
            self.assertEqual((zipped.getinfo("StashNativeDesktop.bundle").external_attr >> 16) & 0o777, 0o755)
            self.assertNotIn("include/StashNative.hpp", zipped.namelist())
        with self.assertRaisesRegex(ValueError, "already exists"):
            package(self.source, self.build, self.output, "macos", "universal", "3.2.0")

    def test_version_mismatch_and_missing_inputs_prevent_publication(self):
        with self.assertRaisesRegex(ValueError, "version"):
            package(self.source, self.build, self.output, "windows", "x64", "3.1.0")
        self.assertFalse(self.output.exists())
        with self.assertRaisesRegex(ValueError, "Missing or empty"):
            package(self.source, self.build, self.output, "windows", "x64", "3.2.0")
        self.assertFalse(self.output.exists())

    def test_partial_or_empty_windows_build_does_not_create_an_archive(self):
        self.write(self.build / "Release/StashNativeDesktop.dll", b"DLL")
        with self.assertRaisesRegex(ValueError, "StashNativeDesktop.lib"):
            package(self.source, self.build, self.output, "windows", "x64", "3.2.0")
        self.write(self.build / "Release/StashNativeDesktop.lib", b"import library")
        self.write(self.build / "Release/StashNativeDesktop.dll", b"")
        with self.assertRaisesRegex(ValueError, "StashNativeDesktop.dll"):
            package(self.source, self.build, self.output, "windows", "x64", "3.2.0")
        self.assertFalse(self.output.exists())

    def test_wrong_platform_architecture_is_rejected(self):
        for platform, arch in (("macos", "arm64"), ("windows", "universal")):
            with self.subTest(platform=platform), self.assertRaises(ValueError):
                package(self.source, self.build, self.output, platform, arch, "3.2.0")
