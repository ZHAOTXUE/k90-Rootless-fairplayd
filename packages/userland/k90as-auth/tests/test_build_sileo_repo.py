# SPDX-License-Identifier: GPL-3.0-or-later
import hashlib
import io
import subprocess
import sys
import tarfile
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
SCRIPT = ROOT / "scripts" / "build_sileo_repo.py"


def make_deb(directory, version, arch):
    """A package with a control file only, joined by the script build.sh uses."""
    control = (
        f"Package: dev.idroid.ext.appleauth\nVersion: {version}\nArchitecture: {arch}\n"
        "Depends: ellekit (>= 1.2)\nDescription: test\n"
    ).encode()
    archive = directory / "tar.gz"
    with tarfile.open(archive, "w:gz") as tar:
        info = tarfile.TarInfo("./control")
        info.size = len(control)
        tar.addfile(info, io.BytesIO(control))
    deb = directory / f"dev.idroid.ext.appleauth_{version}_{arch}.deb"
    subprocess.run(
        [sys.executable, str(ROOT / "scripts" / "pack_deb.py"), archive, archive, deb],
        check=True, capture_output=True,
    )
    archive.unlink()
    return deb


class ArchitectureTests(unittest.TestCase):
    def build(self, *packages):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        debs = Path(tmp.name) / "debs"
        debs.mkdir()
        made = [make_deb(debs, version, arch) for version, arch in packages]
        out = Path(tmp.name) / "out"
        subprocess.run(
            [
                sys.executable, str(SCRIPT), "--debs-dir", str(debs), "--out-dir", str(out),
                "--static-dir", str(ROOT / "repo"), "--site-dir", str(ROOT / "site"),
                "--base-url", "https://example.test",
            ],
            check=True, capture_output=True, text=True,
        )
        return out, made

    def test_both_bootstraps_get_the_newest_version(self):
        out, made = self.build(
            ("0.6.0", "iphoneos-arm64"),
            ("0.10.0", "iphoneos-arm64"),
            ("0.10.0", "iphoneos-arm64e"),
        )
        self.assertIn(
            "\nArchitectures: iphoneos-arm64 iphoneos-arm64e\n", (out / "Release").read_text()
        )
        stanzas = [
            dict(line.split(": ", 1) for line in stanza.splitlines())
            for stanza in (out / "Packages").read_text().split("\n\n")
        ]
        self.assertEqual(
            [(s["Version"], s["Architecture"]) for s in stanzas],
            [
                ("0.6.0", "iphoneos-arm64"),
                ("0.10.0", "iphoneos-arm64"),
                ("0.10.0", "iphoneos-arm64e"),
            ],
        )
        self.assertEqual({s["Depends"] for s in stanzas}, {"ellekit (>= 1.2)"})
        page = (out / "install" / "index.html").read_text(encoding="utf-8")
        for deb in made[1:]:
            self.assertIn(f"https://example.test/debs/{deb.name}", page)
            self.assertIn(hashlib.sha256(deb.read_bytes()).hexdigest(), page)
        self.assertNotIn(made[0].name, page)

    def test_page_does_not_offer_an_older_package_as_the_newest(self):
        out, made = self.build(("0.6.0", "iphoneos-arm64"), ("0.7.0", "iphoneos-arm64e"))
        page = (out / "install" / "index.html").read_text(encoding="utf-8")
        self.assertIn(made[1].name, page)
        self.assertNotIn(made[0].name, page)


class OutputDirectoryTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.debs = self.root / "out"
        self.static = self.root / "repo"
        self.debs.mkdir()
        self.static.mkdir()
        (self.static / "index.html").write_bytes(b"landing page")

    def build(self, output, *, debs=None, static=None):
        return subprocess.run(
            [
                sys.executable, str(SCRIPT),
                "--debs-dir", str(debs or self.debs),
                "--static-dir", str(static or self.static),
                "--out-dir", str(output),
            ],
            cwd=self.root,
            capture_output=True,
            text=True,
        )

    def test_output_cannot_replace_package_input(self):
        package = self.debs / "original.deb"
        package.write_bytes(b"keep this input")
        result = self.build(self.debs)
        self.assertTrue(package.is_file(), "the input package was deleted")
        self.assertEqual(package.read_bytes(), b"keep this input")
        self.assertEqual(result.returncode, 2, result.stderr)

    def test_output_cannot_contain_inputs(self):
        site = self.root / "site"
        site.mkdir()
        alias = self.root / "alias"
        alias.symlink_to(site, target_is_directory=True)
        inputs = alias / "inputs"
        inputs.mkdir()
        for option in ("debs", "static"):
            with self.subTest(option=option):
                result = self.build(site, **{option: inputs})
                self.assertEqual(result.returncode, 2, result.stderr)
                self.assertTrue(inputs.is_dir())

    def test_case_alias_cannot_replace_package_input(self):
        alias = self.debs.with_name("OUT")
        if not alias.exists():
            self.skipTest("case-sensitive filesystem")
        result = self.build(alias)
        self.assertEqual(result.returncode, 2, result.stderr)
        self.assertFalse((self.debs / "Packages").exists())

    def test_output_cannot_overlap_static_assets(self):
        for output in (self.static, self.static / "site"):
            with self.subTest(output=output):
                result = self.build(output)
                self.assertEqual(result.returncode, 2, result.stderr)
                self.assertEqual((self.static / "index.html").read_bytes(), b"landing page")
                self.assertFalse((output / "debs").exists())

    def test_output_under_package_input_can_be_rebuilt(self):
        site = self.debs / "sileo-repo"
        site.mkdir()
        stale = site / "stale"
        stale.touch()
        result = self.build(site)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertFalse(stale.exists())
        self.assertEqual((site / "index.html").read_bytes(), b"landing page")
        self.assertTrue((site / "Packages").is_file())
