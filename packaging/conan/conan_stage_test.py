# Copyright (c) 2026  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information
"""Unit tests for packaging/conan/stage.py."""

from __future__ import annotations

import ast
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


class ConanStageTest(unittest.TestCase):
    def test_release_mode_renders_cci_recipe_files(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            out = pathlib.Path(td)
            sha = "b" * 64
            subprocess.run(
                [
                    sys.executable,
                    str(STAGE_PY),
                    "--mode",
                    "release",
                    "--version",
                    "0.16.5",
                    "--sha256",
                    sha,
                    "--out-dir",
                    str(out),
                ],
                check=True,
            )
            cfg = (out / "config.yml").read_text(encoding="utf-8")
            self.assertIn('"0.16.5":', cfg)
            data = (out / "all" / "conandata.yml").read_text(encoding="utf-8")
            self.assertIn(
                "https://github.com/joelbenway/lob/archive/refs/tags/v0.16.5.tar.gz",
                data,
            )
            self.assertIn(sha, data)
            conanfile = (out / "all" / "conanfile.py").read_text(encoding="utf-8")
            self.assertIn('license = "GPL-3.0-or-later"', conanfile)
            self.assertIn("LOB_STATIC_DEFINE", conanfile)
            self.assertIn("rmdir(self,", conanfile)
            self.assertTrue(
                (out / "all" / "test_package" / "test_package.cpp").is_file()
            )
            self.assertTrue(
                (out / "all" / "test_package" / "conanfile.py").is_file()
            )
            self.assertTrue(
                (out / "all" / "test_package" / "CMakeLists.txt").is_file()
            )

    def test_local_mode_copies_repo_sources_for_offline_conan_create(self) -> None:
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
            self.assertTrue((out / "all" / "CMakeLists.txt").is_file())
            self.assertTrue((out / "all" / "COPYING.md").is_file())
            self.assertTrue((out / "all" / "cmake" / "install-rules.cmake").is_file())
            self.assertTrue((out / "all" / "include" / "lob" / "lob.hpp").is_file())
            self.assertTrue((out / "all" / "source" / "lob_solve.cpp").is_file())
            self.assertTrue(
                (out / "all" / "test_package" / "test_package.cpp").is_file()
            )
            conanfile = (out / "all" / "conanfile.py").read_text(encoding="utf-8")
            ast.parse(conanfile)
            self.assertIn("exports_sources", conanfile)
            self.assertIn("cmake_layout(self)", conanfile)
            self.assertNotIn("def source(", conanfile)
            self.assertIn("LOB_STATIC_DEFINE", conanfile)
            self.assertIn("rmdir(self,", conanfile)

    def test_rejects_invalid_sha256_in_release_mode(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            res = subprocess.run(
                [
                    sys.executable,
                    str(STAGE_PY),
                    "--mode",
                    "release",
                    "--version",
                    "0.16.5",
                    "--sha256",
                    "bad",
                    "--out-dir",
                    td,
                ],
                capture_output=True,
                text=True,
            )
            self.assertNotEqual(res.returncode, 0)
            self.assertIn("sha256", res.stderr.lower())

    def test_release_mode_requires_sha256(self) -> None:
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
            self.assertIn("sha256", res.stderr.lower())

    def test_release_mode_normalizes_uppercase_sha256_and_defaults_version(
        self,
    ) -> None:
        expected_version = _read_cmakelists_version()
        with tempfile.TemporaryDirectory() as td:
            out = pathlib.Path(td)
            sha_upper = "CD" * 32
            subprocess.run(
                [
                    sys.executable,
                    str(STAGE_PY),
                    "--mode",
                    "release",
                    "--sha256",
                    sha_upper,
                    "--out-dir",
                    str(out),
                ],
                check=True,
            )
            cfg = (out / "config.yml").read_text(encoding="utf-8")
            self.assertIn(f'"{expected_version}":', cfg)
            data = (out / "all" / "conandata.yml").read_text(encoding="utf-8")
            self.assertIn(
                "https://github.com/joelbenway/lob/archive/refs/tags/"
                f"v{expected_version}.tar.gz",
                data,
            )
            self.assertIn(sha_upper.lower(), data)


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
