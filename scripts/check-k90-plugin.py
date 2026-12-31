#!/usr/bin/env python3
"""Static sanity checks for the K90 pure-plugin fork (adapted to annibale v0.3.13).

Runs on Linux/macOS without Xcode. It does NOT compile or validate behavior on a device.
"""
from __future__ import annotations

import json
import plistlib
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PLUGIN = ROOT / "packages" / "userland" / "k90as-auth"
ERRORS: list[str] = []


def check(cond: bool, msg: str) -> None:
    if cond:
        print(f"ok   {msg}")
    else:
        print(f"FAIL {msg}")
        ERRORS.append(msg)


def main() -> int:
    control = (PLUGIN / "DEBIAN" / "control").read_text(encoding="utf-8")
    check("Package: com.annibale.appleauth" in control, "package id is com.annibale.appleauth")
    check("Version: 0.7.0-k90.3.k90as.1" in control, "package version is 0.7.0-k90.3.k90as.1")
    check("Depends: ellekit" in control, "depends on ellekit")
    check("Conflicts: dev.k90as.appleauth" in control, "replaces the old K90AS package id")
    check("v0.3.13" in control, "declares the annibale v0.3.13 baseline")

    build = (PLUGIN / "build.sh").read_text(encoding="utf-8")
    check("PACKAGE=" in build and 'sed -n' in build, "build.sh reads Package from DEBIAN/control")
    check('IOS_MIN_VER="${IOS_MIN_VER:-26.0}"' in build, "build.sh defaults to iOS 26.0")
    check("redwood_fp_enroll.cpp" in build, "build.sh links the FairPlay enrollment core")
    check("src/fp_enroll" in build, "build.sh includes the FairPlay enrollment headers")
    check("iphoneos-arm64e" not in build, "build.sh is Rootless-only")
    check('deb="$OUT/${PACKAGE}_${VERSION}_${arch}.deb"' in build, "build.sh emits the upstream package name")
    check("DEBIAN/$script" in build and "postinst" in build, "build.sh packs DEBIAN maintainer scripts")

    info = plistlib.loads(
        (PLUGIN / "pkg/var/jb/Applications/AppleAuthImporter.app/Info.plist").read_bytes()
    )
    check(info.get("LSMinimumSystemVersion") == "26.0", "importer LSMinimumSystemVersion is 26.0")
    check(info.get("CFBundleIdentifier") == "com.annibale.appleauth.importer",
          "importer uses the upstream bundle id")

    postinst = (PLUGIN / "DEBIAN" / "postinst").read_text(encoding="utf-8")
    check("0.7.0-k90.3" in postinst and "var/db/annibale-appleauth" in postinst,
          "postinst writes the K90 Control compatibility version")
    check((PLUGIN / "DEBIAN" / "postrm").is_file(), "postrm present")

    filt = plistlib.loads(
        (PLUGIN / "pkg/var/jb/usr/lib/TweakInject/AuthCompat.plist").read_bytes()
    )
    exes = filt["Filter"]["Executables"]
    check(filt["Filter"].get("Mode") == "Any", "AuthCompat filter uses Mode=Any")
    check("appstored" in exes and "AppStore" in exes, "AuthCompat still targets App Store processes")
    check("installd" in exes, "AuthCompat targets installd via the v0.3.13 exception")
    check("mobileactivationd" in exes, "AuthCompat targets mobileactivationd via the v0.3.13 exception")
    check("Setup" in exes, "AuthCompat keeps the Setup target")
    for n in ("com.apple.sbd", "bird", "com.apple.CloudDocs.iCloudDrive",
              "com.apple.CloudDocs.MobileDocuments", "cloudphotod", "dataaccessd"):
        check(n in exes, f"iCloud Stage 2 target present: {n}")

    daemon_dir = PLUGIN / "pkg/var/jb/Library/LaunchDaemons"
    for name in ("anisetted", "nacd", "fairplayd"):
        path = daemon_dir / f"com.annibale.appleauth.{name}.plist"
        check(path.is_file(), f"upstream daemon plist present: {name}")
        data = plistlib.loads(path.read_bytes())
        check(data.get("Label") == f"com.annibale.appleauth.{name}", f"daemon label {name}")
        check(data.get("KeepAlive") is True, f"daemon KeepAlive {name}")
    check(not list(daemon_dir.glob("dev.idroid.ext.*.plist")), "legacy daemon labels removed")

    for script in ("build.sh", "build_deps.sh"):
        rc = subprocess.run(["bash", "-n", str(PLUGIN / script)]).returncode
        check(rc == 0, f"{script} passes bash -n")

    for rel in (
        "src/fp_enroll/redwood_fp_enroll.cpp",
        "src/fp_enroll/redwood_fp_enroll.h",
        "src/fp_enroll/redwood_fp_enroll_assets.h",
        "tests/test_fp_enroll_host.py",
        "src/apns_mint.inc",
        "src/apsd_identity.inc",
        "src/rw_apns_crypto.h",
    ):
        check((PLUGIN / rel).is_file(), f"present: {rel}")
    core_text = (PLUGIN / "src/fp_enroll/redwood_fp_enroll.cpp").read_text(encoding="utf-8")
    check("SPDX-License-Identifier: GPL-3.0-or-later" in core_text, "fp_enroll core keeps GPL header")
    anisette = (PLUGIN / "src/idroid_anisetted.mm").read_text(encoding="utf-8")
    check("/v1/fairplay/auto_enroll" in anisette, "anisetted exposes /v1/fairplay/auto_enroll")
    check("auto_enroll_fairplay" in anisette, "anisetted has auto_enroll_fairplay")
    compat = (PLUGIN / "src/auth_compat.mm").read_text(encoding="utf-8")
    check("fp_maybe_trigger_auto_enroll" in compat, "AuthCompat triggers auto_enroll")
    check("dd_capture_request" in compat, "AuthCompat keeps the App Store request capture")
    check("apsd_identity.inc" in compat, "AuthCompat includes apsd APNs identity hooks")
    check("install_apsd_identity_hooks" in compat, "AuthCompat installs apsd APNs identity hooks")
    check("kRenewFreshMs = 6LL * 60LL * 60LL * 1000LL" in compat, "upstream 6h renewal cache merged")
    check('strstr(cstr, "fmflocator")' in compat, "upstream fmflocator renewal guard merged")
    check("imp_comes_from_image" in compat, "upstream libannibale-mad guard restored")
    check("com.apple.CloudDocs.MobileDocuments" in compat, "AuthCompat covers CloudDocs MobileDocuments")
    functions = (PLUGIN / "src/function_hooks.mm").read_text(encoding="utf-8")
    check("com.apple.sbd" in functions and "ProtectedCloudKeySyncing" in functions,
          "keychain akpu mapping covers iCloud Stage 2 daemons")
    check("is_fairplay_service_name" in functions, "upstream FairPlay service matching restored")

    for test in ("tests/test_jbroot.py", "tests/test_tweak_filter.py", "tests/test_k90_package.py"):
        rc = subprocess.run([sys.executable, test], cwd=PLUGIN).returncode
        check(rc == 0, f"{test} passes")

    try:
        compat = json.loads((ROOT / "compat" / "k90-v0.3.15.json").read_text(encoding="utf-8"))
        check(compat["plugin_source"]["local_package"] == "com.annibale.appleauth",
              "compat records upstream package id")
        check(compat["verification"]["k90_plugin_built"] is True, "compat records the CI build")
        check(compat["build"]["plugin_build"] == "success", "compat records build success")
        check(compat["verification"]["k90_plugin_installed"] is True, "compat records installation")
        if compat["build"]["artifact_downloaded"]:
            check(bool(compat["build"].get("artifact_zip_sha256")), "downloaded artifact has zip SHA-256")
            check(len(compat["build"].get("deb_sha256", {})) >= 1, "downloaded artifact has deb SHA-256")
    except Exception as exc:  # noqa: BLE001
        check(False, f"compat JSON readable: {exc}")

    if ERRORS:
        print(f"\n{len(ERRORS)} check(s) failed")
        return 1
    print("\nAll static checks passed (not a build/test).")
    return 0


if __name__ == "__main__":
    sys.exit(main())



