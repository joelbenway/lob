# Copyright (c) 2026  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information
"""Unit tests for .github/scripts/bump_version.py."""

from __future__ import annotations

import pathlib
import tempfile
import unittest

import bump_version as bv


class BumpVersionTest(unittest.TestCase):
    def _seed_repo(self, root: pathlib.Path) -> None:
        (root / "dart" / "lib" / "src").mkdir(parents=True)
        (root / "python" / "src" / "lob_ballistics").mkdir(parents=True)
        (root / "wasm").mkdir(parents=True)
        (root / "CMakeLists.txt").write_text(
            "project(\n  lob\n  VERSION 0.16.6\n  LANGUAGES CXX)\n",
            encoding="utf-8",
        )
        (root / "dart" / "pubspec.yaml").write_text(
            "name: lob\nversion: 0.16.6\nenvironment:\n  sdk: '>=3.10.0 <4.0.0'\n",
            encoding="utf-8",
        )
        (root / "dart" / "lib" / "src" / "abi_version.dart").write_text(
            "const int expectedAbiMajor = 0;\nconst int expectedAbiMinor = 16;\n",
            encoding="utf-8",
        )
        (root / "python" / "src" / "lob_ballistics" / "_ffi.py").write_text(
            "EXPECTED_ABI_VERSION: tuple[int, int] = (0, 16)\n",
            encoding="utf-8",
        )
        (root / "wasm" / "index.mjs").write_text(
            "const EXPECTED_ABI_MAJOR = 0;\nconst EXPECTED_ABI_MINOR = 16;\n",
            encoding="utf-8",
        )
        (root / "dart" / "CHANGELOG.md").write_text(
            "## 0.16.6\n\n- Previous release.\n",
            encoding="utf-8",
        )

    def test_patch_bump_updates_cmake_pubspec_and_changelog_only(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            root = pathlib.Path(td)
            self._seed_repo(root)
            changed = bv.bump_version(repo_root=root, version="0.16.7")
            rel = [p.relative_to(root).as_posix() for p in changed]
            self.assertEqual(
                rel,
                ["CMakeLists.txt", "dart/pubspec.yaml", "dart/CHANGELOG.md"],
            )
            self.assertIn(
                "  VERSION 0.16.7\n",
                (root / "CMakeLists.txt").read_text(encoding="utf-8"),
            )
            self.assertIn(
                "version: 0.16.7\n",
                (root / "dart" / "pubspec.yaml").read_text(encoding="utf-8"),
            )
            changelog = (root / "dart" / "CHANGELOG.md").read_text(encoding="utf-8")
            self.assertTrue(changelog.startswith("## 0.16.7\n\n- Release 0.16.7."))
            self.assertIn("## 0.16.6\n\n- Previous release.\n", changelog)

            # Re-running is idempotent.
            self.assertEqual(bv.bump_version(repo_root=root, version="0.16.7"), [])

    def test_minor_bump_updates_abi_version_and_custom_changelog(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            root = pathlib.Path(td)
            self._seed_repo(root)
            changed = bv.bump_version(
                repo_root=root,
                version="0.17.0",
                note="Improve ELR solver accuracy.",
            )
            rel = [p.relative_to(root).as_posix() for p in changed]
            self.assertEqual(
                rel,
                [
                    "CMakeLists.txt",
                    "dart/pubspec.yaml",
                    "dart/lib/src/abi_version.dart",
                    "python/src/lob_ballistics/_ffi.py",
                    "wasm/index.mjs",
                    "dart/CHANGELOG.md",
                ],
            )
            abi = (root / "dart" / "lib" / "src" / "abi_version.dart").read_text(
                encoding="utf-8"
            )
            self.assertIn("expectedAbiMajor = 0;", abi)
            self.assertIn("expectedAbiMinor = 17;", abi)
            py_abi = (
                root / "python" / "src" / "lob_ballistics" / "_ffi.py"
            ).read_text(encoding="utf-8")
            self.assertIn("EXPECTED_ABI_VERSION: tuple[int, int] = (0, 17)", py_abi)
            wasm_abi = (root / "wasm" / "index.mjs").read_text(encoding="utf-8")
            self.assertIn("const EXPECTED_ABI_MAJOR = 0;", wasm_abi)
            self.assertIn("const EXPECTED_ABI_MINOR = 17;", wasm_abi)
            changelog = (root / "dart" / "CHANGELOG.md").read_text(encoding="utf-8")
            self.assertTrue(
                changelog.startswith("## 0.17.0\n\n- Improve ELR solver accuracy.\n\n")
            )

    def test_dry_run_makes_no_writes(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            root = pathlib.Path(td)
            self._seed_repo(root)
            changed = bv.bump_version(
                repo_root=root, version="0.16.7", dry_run=True
            )
            self.assertEqual(len(changed), 3)
            self.assertIn(
                "VERSION 0.16.6",
                (root / "CMakeLists.txt").read_text(encoding="utf-8"),
            )

    def test_invalid_version_rejected(self) -> None:
        for bad in ("v0.16.7", "0.16", "0.16.7-rc1", "01.2.3", "0.16.1\u0663"):
            with self.assertRaises(ValueError):
                bv.parse_semver(bad)

    def test_missing_or_duplicate_marker_raises(self) -> None:
        with self.assertRaises(ValueError):
            bv.update_cmakelists("project(lob LANGUAGES CXX)\n", "0.16.7")
        with self.assertRaises(ValueError):
            bv.update_pubspec("name: lob\n", "0.16.7")
        with self.assertRaises(ValueError):
            bv.update_abi_version("const int other = 1;\n", 0, 17)
        with self.assertRaises(ValueError):
            bv.update_python_abi_version("OTHER = (0, 16)\n", 0, 17)
        with self.assertRaises(ValueError):
            bv.update_wasm_abi_version("const OTHER = 0;\n", 0, 17)
        with self.assertRaises(ValueError):
            bv.update_pubspec("version: 0.16.6\nversion: 0.16.5\n", "0.16.7")

    def test_same_version_with_different_changelog_note_raises(self) -> None:
        existing = "## 0.16.6\n\n- Previous release.\n"
        self.assertEqual(
            bv.update_changelog(existing, "0.16.6", note="Previous release."),
            existing,
        )
        with self.assertRaises(ValueError):
            bv.update_changelog(existing, "0.16.6", note="Different note.")

        multiline_note = "First change.\n  Continued."
        multiline_doc = bv.update_changelog(
            "## 0.16.5\n\n- Old.\n", "0.16.6", note=multiline_note
        )
        self.assertEqual(
            bv.update_changelog(multiline_doc, "0.16.6", note=multiline_note),
            multiline_doc,
        )
        with self.assertRaises(ValueError):
            bv.update_changelog(
                multiline_doc, "0.16.6", note="First change.\n  Different."
            )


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
