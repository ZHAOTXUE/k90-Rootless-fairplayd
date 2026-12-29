#!/usr/bin/env python3
"""Static sanity checks for the K90 pure-plugin fork.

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
    check("Package: dev.k90as.appleauth" in control, "package id is dev.k90as.appleauth")
    check("Version: 0.7.0-k90.3" in control, "package version is 0.7.0-k90.3")
    check("Depends: ellekit" in control, "depends on ellekit")

    build = (PLUGIN / "build.sh").read_text(encoding="utf-8")
    check('IOS_MIN_VER="26.0"' in build, "build.sh defaults to iOS 26.0")
    check("dev.k90as.appleauth_${VERSION}" in build, "build.sh emits K90 package name")
    check("redwood_fp_enroll.cpp" in build, "build.sh links the FairPlay enrollment core")
    check("src/fp_enroll" in build, "build.sh includes the FairPlay enrollment headers")

    info = plistlib.loads(
        (PLUGIN / "pkg/var/jb/Applications/AppleAuthImporter.app/Info.plist").read_bytes()
    )
    check(info.get("LSMinimumSystemVersion") == "26.0", "importer LSMinimumSystemVersion is 26.0")

    filt = plistlib.loads(
        (PLUGIN / "pkg/var/jb/usr/lib/TweakInject/AuthCompat.plist").read_bytes()
    )
    exes = filt["Filter"]["Executables"]
    check("installd" not in exes, "AuthCompat filter does not target installd")
    check("mobileactivationd" not in exes, "AuthCompat filter does not target mobileactivationd")
    check("appstored" in exes and "AppStore" in exes, "AuthCompat still targets App Store processes")

    for name in ("anisetted", "nacd", "fairplayd"):
        path = PLUGIN / f"pkg/var/jb/Library/LaunchDaemons/dev.idroid.ext.{name}.plist"
        data = plistlib.loads(path.read_bytes())
        check(data.get("Label") == f"dev.idroid.ext.{name}", f"daemon label {name}")

    for script in ("build.sh", "build_deps.sh"):
        rc = subprocess.run(["bash", "-n", str(PLUGIN / script)]).returncode
        check(rc == 0, f"{script} passes bash -n")

    for rel in (
        "src/fp_enroll/redwood_fp_enroll.cpp",
        "src/fp_enroll/redwood_fp_enroll.h",
        "src/fp_enroll/redwood_fp_enroll_assets.h",
        "tests/test_fp_enroll_host.py",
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
    check((PLUGIN / "src/rw_apns_crypto.h").is_file(), "present: src/rw_apns_crypto.h")
    check((PLUGIN / "src/apns_mint.inc").is_file(), "present: src/apns_mint.inc")

    for test in ("tests/test_jbroot.py", "tests/test_tweak_filter.py"):
        rc = subprocess.run([sys.executable, test], cwd=PLUGIN).returncode
        check(rc == 0, f"{test} passes")

    try:
        compat = json.loads((ROOT / "compat" / "k90-v0.3.11.json").read_text(encoding="utf-8"))
        check(compat["plugin_source"]["local_package"] == "dev.k90as.appleauth", "compat records plugin package")
        check(compat["verification"]["k90_plugin_built"] is True, "compat records the CI build")
        check(compat["build"]["plugin_build"] == "success", "compat records build success")
        check(compat["verification"]["k90_plugin_installed"] is False, "compat does not claim installation")
        if compat["build"]["artifact_downloaded"]:
            check(bool(compat["build"].get("artifact_zip_sha256")), "downloaded artifact has zip SHA-256")
            check(len(compat["build"].get("deb_sha256", {})) == 2, "downloaded artifact has both deb SHA-256s")
    except Exception as exc:  # noqa: BLE001
        check(False, f"compat JSON readable: {exc}")

    if ERRORS:
        print(f"\n{len(ERRORS)} check(s) failed")
        return 1
    print("\nAll static checks passed (not a build/test).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
