# Copyright (c) 2026  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information
"""Unit tests for packaging/vcpkg/stage.py."""

from __future__ import annotations

import json
import pathlib
import re
import subprocess
import sys
import tempfile
import unittest

STAGE_PY = pathlib.Path(__file__).resolve().parent / "stage.py"
REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]


def _read_cmakelists_version() -> str:
    text = (REPO_ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    match = re.search(r"(?m)^\s*VERSION\s+(\d+\.\d+\.\d+)\s*$", text)
    assert match is not None
    return match.group(1)


class VcpkgStageTest(unittest.TestCase):
    def test_release_mode_renders_valid_manifest_and_portfile(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            out = pathlib.Path(td)
            sha = "a" * 128
            subprocess.run(
                [
                    sys.executable,
                    str(STAGE_PY),
                    "--mode",
                    "release",
                    "--version",
                    "0.16.5",
                    "--sha512",
                    sha,
                    "--out-dir",
                    str(out),
                ],
                check=True,
            )
            port = out / "lob"
            manifest = json.loads((port / "vcpkg.json").read_text(encoding="utf-8"))
            self.assertEqual(manifest["name"], "lob")
            self.assertEqual(manifest["version"], "0.16.5")
            self.assertEqual(manifest["license"], "GPL-3.0-or-later")
            portfile = (port / "portfile.cmake").read_text(encoding="utf-8")
            self.assertIn("vcpkg_from_github(", portfile)
            self.assertIn('REF "v${VERSION}"', portfile)
            self.assertIn(f"SHA512 {sha}", portfile)
            self.assertIn("vcpkg_install_copyright(", portfile)
            self.assertIn("COPYING.md", portfile)
            self.assertNotIn("Template portfile", portfile)
            self.assertTrue((port / "usage").is_file())

    def test_local_mode_uses_workspace_without_network(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            out = pathlib.Path(td)
            subprocess.run(
                [
                    sys.executable,
                    str(STAGE_PY),
                    "--mode",
                    "local",
                    "--out-dir",
                    str(out),
                ],
                check=True,
            )
            port = out / "lob"
            portfile = (port / "portfile.cmake").read_text(encoding="utf-8")
            self.assertNotIn("vcpkg_from_github(", portfile)
            self.assertNotIn("Template portfile", portfile)
            self.assertRegex(portfile, r"(?m)^# workspace-source-sha256: [0-9a-f]{64}$")
            self.assertIn(f'set(SOURCE_PATH "{REPO_ROOT.as_posix()}")', portfile)
            self.assertIn("-DCMAKE_INSTALL_INCLUDEDIR=include", portfile)
            self.assertTrue((port / "usage").is_file())

    def test_local_fingerprint_changes_when_source_changes(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            root = pathlib.Path(td)
            (root / "source").mkdir()
            (root / "CMakeLists.txt").write_text("project(lob VERSION 0.16.5)\n")
            src = root / "source" / "lob_convert.cpp"
            src.write_text("int f() { return 1; }\n")
            import stage as vcpkg_stage  # type: ignore[import-not-found]

            fp1 = vcpkg_stage.compute_workspace_fingerprint(root)
            src.write_text("int f() { return 2; }\n")
            fp2 = vcpkg_stage.compute_workspace_fingerprint(root)
            self.assertNotEqual(fp1, fp2)

    def test_rejects_invalid_sha512_in_release_mode(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            res = subprocess.run(
                [
                    sys.executable,
                    str(STAGE_PY),
                    "--mode",
                    "release",
                    "--version",
                    "0.16.5",
                    "--sha512",
                    "not-a-sha",
                    "--out-dir",
                    td,
                ],
                capture_output=True,
                text=True,
            )
            self.assertNotEqual(res.returncode, 0)
            self.assertIn("sha512", res.stderr.lower())

            res_zero = subprocess.run(
                [
                    sys.executable,
                    str(STAGE_PY),
                    "--mode",
                    "release",
                    "--version",
                    "0.16.5",
                    "--sha512",
                    "0" * 128,
                    "--out-dir",
                    td,
                ],
                capture_output=True,
                text=True,
            )
            self.assertNotEqual(res_zero.returncode, 0)
            self.assertIn("sha512", res_zero.stderr.lower())

    def test_release_mode_requires_sha512(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            res = subprocess.run(
                [
                    sys.executable,
                    str(STAGE_PY),
                    "--mode",
                    "release",
                    "--version",
                    "0.16.5",
                    "--out-dir",
                    td,
                ],
                capture_output=True,
                text=True,
            )
            self.assertNotEqual(res.returncode, 0)
            self.assertIn("sha512", res.stderr.lower())

            res_zero = subprocess.run(
                [
                    sys.executable,
                    str(STAGE_PY),
                    "--mode",
                    "release",
                    "--version",
                    "0.16.5",
                    "--sha512",
                    "0" * 128,
                    "--out-dir",
                    td,
                ],
                capture_output=True,
                text=True,
            )
            self.assertNotEqual(res_zero.returncode, 0)
            self.assertIn("sha512", res_zero.stderr.lower())

    def test_default_version_reads_cmakelists(self) -> None:
        expected_version = _read_cmakelists_version()
        with tempfile.TemporaryDirectory() as td:
            out = pathlib.Path(td)
            subprocess.run(
                [
                    sys.executable,
                    str(STAGE_PY),
                    "--mode",
                    "local",
                    "--out-dir",
                    str(out),
                ],
                check=True,
            )
            manifest = json.loads(
                (out / "lob" / "vcpkg.json").read_text(encoding="utf-8")
            )
            self.assertEqual(manifest["version"], expected_version)

    def test_release_mode_normalizes_uppercase_sha512(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            out = pathlib.Path(td)
            sha_upper = "AB" * 64
            subprocess.run(
                [
                    sys.executable,
                    str(STAGE_PY),
                    "--mode",
                    "release",
                    "--version",
                    "0.17.0",
                    "--sha512",
                    sha_upper,
                    "--out-dir",
                    str(out),
                ],
                check=True,
            )
            port = out / "lob"
            manifest = json.loads((port / "vcpkg.json").read_text(encoding="utf-8"))
            self.assertEqual(manifest["version"], "0.17.0")
            portfile = (port / "portfile.cmake").read_text(encoding="utf-8")
            self.assertIn(f"SHA512 {sha_upper.lower()}", portfile)


if __name__ == "__main__":
    unittest.main()

# This file is part of lob.
#
# lob is free software: you can redistribute it and/or modify it under the
# terms of the GNU General Public License as published by the Free Software
# Foundation, either version 3 of the License, or (at your option) any later
# version.
#
# lob is distributed in the hope that it will be useful, but WITHOUT ANY
# WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
# A PARTICULAR PURPOSE. See the GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License along with
# lob. If not, see <https://www.gnu.org/licenses/>.
