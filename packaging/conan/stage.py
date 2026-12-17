#!/usr/bin/env python3
# Copyright (c) 2026  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information
"""Stage the lob Conan 2 recipe in local offline or release CCI PR mode."""

from __future__ import annotations

import argparse
import pathlib
import re
import shutil

SCRIPT_DIR = pathlib.Path(__file__).resolve().parent
REPO_ROOT = SCRIPT_DIR.parents[1]
TEMPLATE_DIR = SCRIPT_DIR / "recipes" / "lob"

VERSION_RE = re.compile(r"(?m)^\s*VERSION\s+(?P<value>\d+\.\d+\.\d+)\s*$")
SHA256_RE = re.compile(r"^[0-9a-fA-F]{64}$")

LOCAL_SOURCE_FILES = ("CMakeLists.txt", "COPYING.md")
LOCAL_SOURCE_DIRS = ("cmake", "include", "source")

FILES_IMPORT_RE = re.compile(
    r"^from conan\.tools\.files import copy, get, rmdir$", re.MULTILINE
)
IMPLEMENTS_RE = re.compile(
    r'^    implements = \["auto_shared_fpic"\]$', re.MULTILINE
)
LAYOUT_RE = re.compile(r'cmake_layout\(self, src_folder="src"\)')
SOURCE_METHOD_RE = re.compile(
    r"    def source\(self\):\n"
    r'        get\(self, \*\*self\.conan_data\["sources"\]\[self\.version\], '
    r"strip_root=True\)\n\n"
)


def read_project_version(cmakelists_path: pathlib.Path) -> str:
    """Read PROJECT_VERSION from the root CMakeLists.txt."""
    text = cmakelists_path.read_text(encoding="utf-8")
    match = VERSION_RE.search(text)
    if match is None:
        raise ValueError(f"Could not find PROJECT VERSION in {cmakelists_path}")
    return match.group("value")


def validate_sha256(sha256: str | None) -> str:
    """Validate and normalize a 64-character hexadecimal SHA-256 digest."""
    if sha256 is None or not SHA256_RE.fullmatch(sha256):
        raise ValueError(
            "--sha256 must be a 64-character hexadecimal digest in release mode"
        )
    return sha256.lower()


def render_config_yml(version: str) -> str:
    """Render ConanCenter config.yml for the target version."""
    return f'versions:\n  "{version}":\n    folder: all\n'


def render_conandata_yml(version: str, sha256: str) -> str:
    """Render ConanCenter conandata.yml with GitHub release archive and SHA-256."""
    url = f"https://github.com/joelbenway/lob/archive/refs/tags/v{version}.tar.gz"
    return (
        "sources:\n"
        f'  "{version}":\n'
        f'    url: "{url}"\n'
        f'    sha256: "{sha256}"\n'
    )


def _sub_exactly_once(
    pattern: re.Pattern[str], replacement: str, text: str, label: str
) -> str:
    rendered, count = pattern.subn(replacement, text, count=1)
    if count != 1:
        raise ValueError(f"Template conanfile.py is missing expected {label}")
    return rendered


def render_local_conanfile(template: str) -> str:
    """Transform the CCI conanfile.py into an offline exports_sources variant."""
    rendered = _sub_exactly_once(
        FILES_IMPORT_RE,
        "from conan.tools.files import copy, rmdir",
        template,
        "conan.tools.files import",
    )
    exports_block = (
        '    implements = ["auto_shared_fpic"]\n'
        "    exports_sources = (\n"
        '        "CMakeLists.txt",\n'
        '        "COPYING.md",\n'
        '        "cmake/*",\n'
        '        "include/*",\n'
        '        "source/*",\n'
        "    )"
    )
    rendered = _sub_exactly_once(
        IMPLEMENTS_RE, exports_block, rendered, "implements attribute"
    )
    rendered = _sub_exactly_once(
        LAYOUT_RE, "cmake_layout(self)", rendered, "cmake_layout call"
    )
    rendered = _sub_exactly_once(
        SOURCE_METHOD_RE, "", rendered, "source() method"
    )
    return rendered


def _copy_test_package(all_dir: pathlib.Path) -> None:
    shutil.copytree(
        TEMPLATE_DIR / "all" / "test_package",
        all_dir / "test_package",
        dirs_exist_ok=True,
        ignore=shutil.ignore_patterns("__pycache__", "*.pyc"),
    )


def stage_recipe(
    *,
    mode: str,
    out_dir: pathlib.Path,
    version: str | None,
    sha256: str | None,
) -> pathlib.Path:
    """Stage the Conan 2 recipe into <out_dir>/."""
    all_dir = out_dir / "all"
    all_dir.mkdir(parents=True, exist_ok=True)
    template_conanfile = (TEMPLATE_DIR / "all" / "conanfile.py").read_text(
        encoding="utf-8"
    )

    if mode == "local":
        for filename in LOCAL_SOURCE_FILES:
            shutil.copy2(REPO_ROOT / filename, all_dir / filename)
        for dirname in LOCAL_SOURCE_DIRS:
            shutil.copytree(
                REPO_ROOT / dirname,
                all_dir / dirname,
                dirs_exist_ok=True,
                ignore=shutil.ignore_patterns("__pycache__", "*.pyc"),
            )
        (all_dir / "conanfile.py").write_text(
            render_local_conanfile(template_conanfile), encoding="utf-8"
        )
        _copy_test_package(all_dir)
        return all_dir

    resolved_version = version or read_project_version(REPO_ROOT / "CMakeLists.txt")
    normalized_sha = validate_sha256(sha256)
    (out_dir / "config.yml").write_text(
        render_config_yml(resolved_version), encoding="utf-8"
    )
    (all_dir / "conandata.yml").write_text(
        render_conandata_yml(resolved_version, normalized_sha), encoding="utf-8"
    )
    (all_dir / "conanfile.py").write_text(template_conanfile, encoding="utf-8")
    _copy_test_package(all_dir)
    return out_dir


def build_parser() -> argparse.ArgumentParser:
    """Create the CLI argument parser."""
    parser = argparse.ArgumentParser(
        description="Stage the lob Conan 2 recipe for local CI or CCI release PRs."
    )
    parser.add_argument(
        "--mode",
        required=True,
        choices=["local", "release"],
        help="Staging mode: 'local' exports workspace; 'release' sets SHA-256.",
    )
    parser.add_argument(
        "--out-dir",
        required=True,
        type=pathlib.Path,
        help="Output directory where the staged Conan recipe will be written.",
    )
    parser.add_argument(
        "--version",
        default=None,
        help="Package version (defaults to PROJECT_VERSION from CMakeLists.txt).",
    )
    parser.add_argument(
        "--sha256",
        default=None,
        help="64-char hex SHA-256 of release archive (required in release mode).",
    )
    return parser


def main(argv: list[str] | None = None) -> int:
    """CLI entry point."""
    parser = build_parser()
    args = parser.parse_args(argv)
    try:
        stage_recipe(
            mode=args.mode,
            out_dir=args.out_dir,
            version=args.version,
            sha256=args.sha256,
        )
    except ValueError as exc:
        parser.error(str(exc))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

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
