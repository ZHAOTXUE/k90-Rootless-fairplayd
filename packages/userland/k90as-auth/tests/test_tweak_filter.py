# SPDX-License-Identifier: GPL-3.0-or-later
import plistlib
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
# K90 libannibale-tweaks hard-denies these processes; the K90 fork does not load
# AuthCompat there even though auth_compat.mm still contains the conditional hooks.
K90_DENIED = {"installd", "mobileactivationd"}


class TweakFilterTests(unittest.TestCase):
    def test_every_hooked_process_loads_the_tweak(self):
        """Every non-denied process that has hooks must be allowed by the filter."""
        plist = ROOT / "pkg/var/jb/usr/lib/TweakInject/AuthCompat.plist"
        rules = plistlib.loads(plist.read_bytes())["Filter"]
        # libannibale-tweaks defaults to AND across target categories.  With both
        # Bundles and Executables present, appstored/akd/etc. would never load unless
        # the process matched both; Mode=Any makes either category sufficient.
        self.assertEqual(rules.get("Mode"), "Any", "K90 filter must use Mode=Any")
        allowed = set(rules["Executables"])
        if "com.apple.purplebuddy" in rules["Bundles"]:
            allowed.add("Setup")  # the bundle's executable
        self.assertTrue(K90_DENIED.isdisjoint(allowed), "K90 denylist targets must not be in filter")
        for name in ("function_hooks.mm", "auth_compat.mm"):
            source = (ROOT / "src" / name).read_text(encoding="utf-8")
            lists = re.findall(r"k(?:Auth|Keychain|Store)Procs\[\] = \{(.*?)\};", source, re.S)
            self.assertEqual(len(lists), 2, name)
            hooked = set(re.findall(r'"([^"]+)"', "".join(lists)))
            self.assertEqual((hooked - K90_DENIED) - allowed, set(), name)


if __name__ == "__main__":
    unittest.main()
