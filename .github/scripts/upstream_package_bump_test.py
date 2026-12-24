# Copyright (c) 2026  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information
"""Unit tests for .github/scripts/upstream_package_bump.py."""

from __future__ import annotations

import contextlib
import hashlib
import io
import json
import os
import pathlib
import tempfile
import unittest
import urllib.error
from unittest import mock

import upstream_package_bump as bump


class UpstreamPackageBumpTest(unittest.TestCase):
    def test_verify_tag_matches_cmake(self) -> None:
        cmake = "project(\n  lob\n  VERSION 0.16.5\n  LANGUAGES CXX)\n"
        self.assertEqual(bump.verify_tag_matches_cmake("v0.16.5", cmake), "0.16.5")
        with self.assertRaises(SystemExit):
            bump.verify_tag_matches_cmake("v0.16.6", cmake)
        with self.assertRaises(SystemExit):
            bump.verify_tag_matches_cmake("0.16.5", cmake)
        with self.assertRaises(SystemExit):
            bump.verify_tag_matches_cmake("v0.16.5-rc1", cmake)
        with self.assertRaises(SystemExit):
            bump.verify_tag_matches_cmake("v0.16.5", "project(lob LANGUAGES CXX)\n")

    def test_vcpkg_status_skips_when_not_onboarded_or_already_published(self) -> None:
        should, _ = bump.check_vcpkg_status("0.16.5", None)
        self.assertFalse(should)
        same = json.dumps({"name": "lob", "version": "0.16.5"}).encode("utf-8")
        should, _ = bump.check_vcpkg_status("0.16.5", same)
        self.assertFalse(should)
        same_semver = json.dumps(
            {"name": "lob", "version-semver": "0.16.5"}
        ).encode("utf-8")
        should, _ = bump.check_vcpkg_status("0.16.5", same_semver)
        self.assertFalse(should)
        older = json.dumps({"name": "lob", "version": "0.16.4"}).encode("utf-8")
        should, _ = bump.check_vcpkg_status("0.16.5", older)
        self.assertTrue(should)
        newer_manifest = json.dumps({"name": "lob", "version": "0.16.6"}).encode(
            "utf-8"
        )
        versions_history = json.dumps(
            {
                "versions": [
                    {"git-tree": "2" * 40, "version": "0.16.6", "port-version": 0},
                    {"git-tree": "1" * 40, "version": "0.16.5", "port-version": 0},
                ]
            }
        ).encode("utf-8")
        should, _ = bump.check_vcpkg_status("0.16.5", newer_manifest, versions_history)
        self.assertFalse(should)
        should, _ = bump.check_vcpkg_status("0.16.7", newer_manifest, versions_history)
        self.assertTrue(should)

    def test_conan_status_skips_when_not_onboarded_or_already_published(self) -> None:
        should, _ = bump.check_conan_status("0.16.5", None)
        self.assertFalse(should)
        same = 'versions:\n  "0.16.5":\n    folder: all\n'
        should, _ = bump.check_conan_status("0.16.5", same)
        self.assertFalse(should)
        same_single = "versions:\n  '0.16.5':\n    folder: all\n"
        should, _ = bump.check_conan_status("0.16.5", same_single)
        self.assertFalse(should)
        same_unquoted = "versions:\n  0.16.5: # current\n    folder: all\n"
        should, _ = bump.check_conan_status("0.16.5", same_unquoted)
        self.assertFalse(should)
        same_inline = 'versions:\n  "0.16.5": {folder: all}\n'
        should, _ = bump.check_conan_status("0.16.5", same_inline)
        self.assertFalse(should)
        older = (
            'versions:\n  "0.16.4":\n    folder: all\n'
            'other:\n  "0.16.5":\n    ignored: true\n'
        )
        should, _ = bump.check_conan_status("0.16.5", older)
        self.assertTrue(should)

    def test_compute_hashes_matches_hashlib(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            f = pathlib.Path(td) / "lob.tar.gz"
            payload = b"lob release archive bytes"
            f.write_bytes(payload)
            sha256, sha512 = bump.compute_hashes(f)
            self.assertEqual(sha256, hashlib.sha256(payload).hexdigest())
            self.assertEqual(sha512, hashlib.sha512(payload).hexdigest())

    def test_fetch_bytes_or_none_handles_404_and_errors(self) -> None:
        err_404 = urllib.error.HTTPError(
            url="https://example.com",
            code=404,
            msg="Not Found",
            hdrs=None,  # type: ignore[arg-type]
            fp=None,
        )
        with mock.patch("urllib.request.urlopen", side_effect=err_404):
            self.assertIsNone(bump.fetch_bytes_or_none("https://example.com"))

        err_500 = urllib.error.HTTPError(
            url="https://example.com",
            code=500,
            msg="Server Error",
            hdrs=None,  # type: ignore[arg-type]
            fp=None,
        )
        with mock.patch("urllib.request.urlopen", side_effect=err_500):
            with self.assertRaises(SystemExit):
                bump.fetch_bytes_or_none("https://example.com")

    def test_cli_check_upstream_404_skips_and_writes_github_output(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            td_path = pathlib.Path(td)
            cmake_path = td_path / "CMakeLists.txt"
            cmake_path.write_text(
                "project(\n  lob\n  VERSION 0.16.5\n  LANGUAGES CXX)\n",
                encoding="utf-8",
            )
            gh_output = td_path / "github_output.txt"

            with (
                mock.patch.object(bump, "fetch_bytes_or_none", return_value=None)
                as fetch_mock,
                mock.patch.dict(os.environ, {"GITHUB_OUTPUT": str(gh_output)}),
            ):
                rc = bump.main(
                    [
                        "check-upstream",
                        "--registry",
                        "vcpkg",
                        "--tag",
                        "v0.16.5",
                        "--cmakelists",
                        str(cmake_path),
                    ]
                )
            self.assertEqual(rc, 0)
            fetch_mock.assert_called_once_with(bump.VCPKG_MANIFEST_URL)
            out_text = gh_output.read_text(encoding="utf-8")
            self.assertIn("should_publish=false\n", out_text)
            self.assertIn("version=0.16.5\n", out_text)

    def test_cli_check_upstream_proceeds_for_new_version(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            td_path = pathlib.Path(td)
            cmake_path = td_path / "CMakeLists.txt"
            cmake_path.write_text(
                "project(\n  lob\n  VERSION 0.16.5\n  LANGUAGES CXX)\n",
                encoding="utf-8",
            )
            gh_output = td_path / "github_output.txt"
            older_yml = b'versions:\n  "0.16.4":\n    folder: all\n'

            with (
                mock.patch.object(bump, "fetch_bytes_or_none", return_value=older_yml)
                as fetch_mock,
                mock.patch.dict(os.environ, {"GITHUB_OUTPUT": str(gh_output)}),
            ):
                rc = bump.main(
                    [
                        "check-upstream",
                        "--registry",
                        "conan",
                        "--tag",
                        "v0.16.5",
                        "--cmakelists",
                        str(cmake_path),
                    ]
                )
            self.assertEqual(rc, 0)
            fetch_mock.assert_called_once_with(bump.CONAN_CONFIG_URL)
            out_text = gh_output.read_text(encoding="utf-8")
            self.assertIn("should_publish=true\n", out_text)
            self.assertIn("version=0.16.5\n", out_text)

    def test_cli_hashes_prints_sha256_and_sha512(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            archive = pathlib.Path(td) / "lob.tar.gz"
            payload = b"archive-content"
            archive.write_bytes(payload)
            stdout = io.StringIO()
            with contextlib.redirect_stdout(stdout):
                rc = bump.main(["hashes", "--archive", str(archive)])
            self.assertEqual(rc, 0)
            lines = stdout.getvalue().splitlines()
            self.assertEqual(
                lines,
                [
                    f"sha256={hashlib.sha256(payload).hexdigest()}",
                    f"sha512={hashlib.sha512(payload).hexdigest()}",
                ],
            )

    def test_merge_conan_config_and_data_preserves_existing_versions(self) -> None:
        existing_cfg = 'versions:\n  "0.16.4": {folder: all}\n'
        merged_cfg = bump.merge_conan_config(existing_cfg, "0.16.5")
        self.assertIn('"0.16.4": {folder: all}', merged_cfg)
        self.assertIn('"0.16.5":\n    folder: all', merged_cfg)
        self.assertEqual(bump.merge_conan_config(merged_cfg, "0.16.5"), merged_cfg)
        self.assertEqual(bump.merge_conan_config(existing_cfg, "0.16.4"), existing_cfg)

        existing_data = (
            "sources:\n"
            '  "0.16.4":\n'
            '    url: "https://example.com/v0.16.4.tar.gz"\n'
            f'    sha256: "{"0" * 64}"\n'
        )
        new_url = "https://github.com/joelbenway/lob/archive/refs/tags/v0.16.5.tar.gz"
        new_sha = "a" * 64
        merged_data = bump.merge_conan_data(existing_data, "0.16.5", new_url, new_sha)
        self.assertIn('"0.16.4":', merged_data)
        self.assertIn(f'url: "{new_url}"', merged_data)
        self.assertIn(f'sha256: "{new_sha}"', merged_data)
        self.assertEqual(
            bump.merge_conan_data(merged_data, "0.16.5", new_url, new_sha),
            merged_data,
        )

    def test_update_conan_recipe_merges_into_existing_tree(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            td_path = pathlib.Path(td)
            staged = td_path / "staged"
            (staged / "all" / "test_package").mkdir(parents=True)
            (staged / "config.yml").write_text(
                'versions:\n  "0.16.5":\n    folder: all\n', encoding="utf-8"
            )
            (staged / "all" / "conandata.yml").write_text(
                "sources:\n"
                '  "0.16.5":\n'
                '    url: "https://example.com/v0.16.5.tar.gz"\n'
                f'    sha256: "{"b" * 64}"\n',
                encoding="utf-8",
            )
            (staged / "all" / "conanfile.py").write_text("# new recipe\n")
            (staged / "all" / "test_package" / "test_package.cpp").write_text(
                "// new\n"
            )
            (staged / "all" / "test_package" / "__pycache__").mkdir()
            (
                staged
                / "all"
                / "test_package"
                / "__pycache__"
                / "conanfile.cpython-312.pyc"
            ).write_bytes(b"pyc")
            (staged / "all" / "test_package" / "stray.pyc").write_bytes(b"pyc")

            target = td_path / "target"
            (target / "all" / "test_package").mkdir(parents=True)
            (target / "config.yml").write_text(
                'versions:\n  "0.16.4":\n    folder: all\n', encoding="utf-8"
            )
            (target / "all" / "conandata.yml").write_text(
                "sources:\n"
                '  "0.16.4":\n'
                '    url: "https://example.com/v0.16.4.tar.gz"\n'
                f'    sha256: "{"0" * 64}"\n',
                encoding="utf-8",
            )
            (target / "all" / "conanfile.py").write_text("# old recipe\n")
            (target / "all" / "test_package" / "stale.txt").write_text("stale\n")

            with self.assertRaises(ValueError):
                bump.update_conan_recipe(
                    staged_dir=staged,
                    target_dir=target,
                    version="v0.16.5",
                    sha256="b" * 64,
                )
            with self.assertRaises(ValueError):
                bump.update_conan_recipe(
                    staged_dir=staged,
                    target_dir=target,
                    version="0.16.5",
                    sha256="not-sha",
                )

            bump.main(
                [
                    "update-conan",
                    "--staged-dir",
                    str(staged),
                    "--target-dir",
                    str(target),
                    "--version",
                    "0.16.5",
                    "--sha256",
                    "b" * 64,
                ]
            )

            cfg_out = (target / "config.yml").read_text(encoding="utf-8")
            self.assertIn('"0.16.4":', cfg_out)
            self.assertIn('"0.16.5":', cfg_out)
            data_out = (target / "all" / "conandata.yml").read_text(encoding="utf-8")
            self.assertIn('"0.16.4":', data_out)
            self.assertIn('"0.16.5":', data_out)
            self.assertEqual(
                (target / "all" / "conanfile.py").read_text(encoding="utf-8"),
                "# new recipe\n",
            )
            self.assertFalse((target / "all" / "test_package" / "stale.txt").exists())
            self.assertFalse(
                (target / "all" / "test_package" / "__pycache__").exists()
            )
            self.assertFalse((target / "all" / "test_package" / "stray.pyc").exists())
            self.assertTrue(
                (target / "all" / "test_package" / "test_package.cpp").exists()
            )

    def test_spack_status_skips_when_not_onboarded_or_already_published(self) -> None:
        should, _ = bump.check_spack_status("0.16.6", None)
        self.assertFalse(should)
        sample = (
            "class Lob(CMakePackage):\n"
            f'    version("0.16.6", sha256="{"a" * 64}")\n'
        )
        should, _ = bump.check_spack_status("0.16.6", sample)
        self.assertFalse(should)
        should, _ = bump.check_spack_status("0.16.7", sample)
        self.assertTrue(should)
        single_quoted = f"    version('0.16.6', sha256='{'a' * 64}')\n"
        should, _ = bump.check_spack_status("0.16.6", single_quoted)
        self.assertFalse(should)

    def test_merge_and_update_spack_package(self) -> None:
        existing = (
            "class Lob(CMakePackage):\n"
            f'    version("0.16.6", sha256="{"a" * 64}")\n'
        )
        new_sha = "b" * 64
        merged = bump.merge_spack_package(existing, "0.16.7", new_sha)
        self.assertIn(f'    version("0.16.7", sha256="{new_sha}")\n', merged)
        self.assertIn(f'    version("0.16.6", sha256="{"a" * 64}")\n', merged)
        self.assertLess(merged.index("0.16.7"), merged.index("0.16.6"))
        self.assertEqual(bump.merge_spack_package(merged, "0.16.7", new_sha), merged)

        with self.assertRaises(ValueError):
            bump.merge_spack_package(existing, "v0.16.7", new_sha)
        with self.assertRaises(ValueError):
            bump.merge_spack_package(existing, "0.16.7", "bad-sha")
        with self.assertRaises(ValueError):
            bump.merge_spack_package("class Lob:\n    pass\n", "0.16.7", new_sha)

        with tempfile.TemporaryDirectory() as td:
            pkg_path = pathlib.Path(td) / "package.py"
            pkg_path.write_text(existing, encoding="utf-8")
            bump.main(
                [
                    "update-spack",
                    "--package-py",
                    str(pkg_path),
                    "--version",
                    "0.16.7",
                    "--sha256",
                    new_sha.upper(),
                ]
            )
            updated = pkg_path.read_text(encoding="utf-8")
            self.assertIn(f'    version("0.16.7", sha256="{new_sha}")\n', updated)

    def test_cli_check_upstream_spack(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            td_path = pathlib.Path(td)
            cmake_path = td_path / "CMakeLists.txt"
            cmake_path.write_text(
                "project(\n  lob\n  VERSION 0.16.7\n  LANGUAGES CXX)\n",
                encoding="utf-8",
            )
            gh_output = td_path / "github_output.txt"
            older_py = f'    version("0.16.6", sha256="{"a" * 64}")\n'.encode("utf-8")
            with (
                mock.patch.object(bump, "fetch_bytes_or_none", return_value=older_py)
                as fetch_mock,
                mock.patch.dict(os.environ, {"GITHUB_OUTPUT": str(gh_output)}),
            ):
                rc = bump.main(
                    [
                        "check-upstream",
                        "--registry",
                        "spack",
                        "--tag",
                        "v0.16.7",
                        "--cmakelists",
                        str(cmake_path),
                    ]
                )
            self.assertEqual(rc, 0)
            fetch_mock.assert_called_once_with(bump.SPACK_PACKAGE_URL)
            out_text = gh_output.read_text(encoding="utf-8")
            self.assertIn("should_publish=true\n", out_text)
            self.assertIn("version=0.16.7\n", out_text)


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
