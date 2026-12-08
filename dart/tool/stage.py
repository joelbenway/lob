#!/usr/bin/env python3
# Copyright (c) 2026  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information

"""Stage a self-contained pub.dev package for `lob` into build/dart/."""

from __future__ import annotations

import argparse
import base64
import re
import shutil
import sys
from pathlib import Path

WASM_MAGIC = b"\x00asm"
PROTECTED_REPO_DIRS = (
    "dart",
    "source",
    "include",
    "docs",
    ".git",
    "wasm",
    "python",
    "test",
    ".github",
)

PORTABLE_LOB_EXPORT_HPP = """\
// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef LOB_EXPORT_HPP
#define LOB_EXPORT_HPP

#ifdef LOB_STATIC_DEFINE
#  define LOB_EXPORT
#  define LOB_NO_EXPORT
#else
#  if defined(_WIN32) || defined(__CYGWIN__)
#    ifdef LOB_BUILDING_DLL
#      define LOB_EXPORT __declspec(dllexport)
#    else
#      define LOB_EXPORT __declspec(dllimport)
#    endif
#    define LOB_NO_EXPORT
#  elif (defined(__GNUC__) && __GNUC__ >= 4) || defined(__clang__)
#    define LOB_EXPORT __attribute__((visibility("default")))
#    define LOB_NO_EXPORT __attribute__((visibility("hidden")))
#  else
#    define LOB_EXPORT
#    define LOB_NO_EXPORT
#  endif
#endif

#endif  // LOB_EXPORT_HPP
"""

WASM_BYTES_TEMPLATE = """\
// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

/// Base64-encoded standalone `lob_standalone.wasm` binary populated by
/// `dart/tool/stage.py`.
const String lobWasmBase64 =
    '{b64}';

// This file is part of lob.
//
// lob is free software: you can redistribute it and/or modify it under the
// terms of the GNU General Public License as published by the Free Software
// Foundation, either version 3 of the License, or (at your option) any later
// version.
//
// lob is distributed in the hope that it will be useful, but WITHOUT ANY
// WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
// A PARTICULAR PURPOSE. See the GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License along with
// lob. If not, see <https://www.gnu.org/licenses/>.
"""


def read_cmake_version(cmake_lists: Path) -> tuple[str, int, int, int]:
    """Extract PROJECT_VERSION (major.minor.patch) from CMakeLists.txt."""
    content = cmake_lists.read_text(encoding="utf-8")
    match = re.search(
        r"^\s*VERSION\s+(\d+)\.(\d+)\.(\d+)\s*$",
        content,
        flags=re.MULTILINE,
    )
    if match is None:
        raise ValueError(f"Could not find PROJECT_VERSION in {cmake_lists}")
    major, minor, patch = (int(match.group(i)) for i in (1, 2, 3))
    return f"{major}.{minor}.{patch}", major, minor, patch


def verify_changelog_version(changelog: Path, expected_version: str) -> None:
    """Ensure the top heading in CHANGELOG.md matches PROJECT_VERSION."""
    content = changelog.read_text(encoding="utf-8")
    match = re.search(
        r"^##\s+(.+?)\s*$",
        content,
        flags=re.MULTILINE,
    )
    if match is None:
        raise ValueError(
            f"Could not find top level-2 heading (## ...) in {changelog}"
        )
    first_heading = match.group(1)
    if not re.fullmatch(
        rf"\[?{re.escape(expected_version)}\]?(?:\s+.*)?",
        first_heading,
    ):
        raise ValueError(
            f"{changelog} top heading is {first_heading!r}, "
            f"expected {expected_version} from CMakeLists.txt"
        )


def verify_pubspec_version(pubspec: Path, expected_version: str) -> None:
    """Ensure pubspec.yaml version matches PROJECT_VERSION."""
    content = pubspec.read_text(encoding="utf-8")
    match = re.search(
        r"^version:\s*(\S+)\s*$",
        content,
        flags=re.MULTILINE,
    )
    if match is None:
        raise ValueError(f"Could not find version field in {pubspec}")
    actual = match.group(1)
    if actual != expected_version:
        raise ValueError(
            f"{pubspec} version is {actual!r}, "
            f"expected {expected_version} from CMakeLists.txt"
        )


def verify_abi_version(
    abi_file: Path,
    expected_major: int,
    expected_minor: int,
) -> None:
    """Ensure abi_version.dart constants match PROJECT_VERSION major.minor."""
    content = abi_file.read_text(encoding="utf-8")
    major_match = re.search(
        r"const\s+int\s+expectedAbiMajor\s*=\s*(\d+)\s*;",
        content,
    )
    minor_match = re.search(
        r"const\s+int\s+expectedAbiMinor\s*=\s*(\d+)\s*;",
        content,
    )
    if major_match is None or minor_match is None:
        raise ValueError(
            f"Could not find expectedAbiMajor/expectedAbiMinor in {abi_file}"
        )
    actual_major = int(major_match.group(1))
    actual_minor = int(minor_match.group(1))
    if (actual_major, actual_minor) != (expected_major, expected_minor):
        raise ValueError(
            f"{abi_file} expects ABI {actual_major}.{actual_minor}, "
            f"expected {expected_major}.{expected_minor} from CMakeLists.txt"
        )


def stamp_pubspec(src: Path, dst: Path, version: str) -> None:
    """Copy pubspec.yaml to dst with version stamped from CMakeLists.txt."""
    content = src.read_text(encoding="utf-8")
    stamped, count = re.subn(
        r"^version:\s*\S+\s*$",
        f"version: {version}",
        content,
        count=1,
        flags=re.MULTILINE,
    )
    if count != 1:
        raise ValueError(f"Could not stamp version field in {src}")
    dst.write_text(stamped, encoding="utf-8")


def render_version_hpp(template_path: Path, dst: Path, version: str) -> None:
    """Render version.hpp from source/version.hpp.in."""
    template = template_path.read_text(encoding="utf-8")
    if "@PROJECT_VERSION@" not in template:
        raise ValueError(
            f"Missing @PROJECT_VERSION@ placeholder in {template_path}"
        )
    rendered = template.replace("@PROJECT_VERSION@", version)
    if not rendered.endswith("\n"):
        rendered += "\n"
    dst.parent.mkdir(parents=True, exist_ok=True)
    dst.write_text(rendered, encoding="utf-8")


def validate_out_dir(repo_root: Path, out_dir: Path) -> None:
    """Refuse staging paths that would overwrite the repo or source trees."""
    resolved_root = repo_root.resolve()
    resolved_out = out_dir.resolve()
    if resolved_out == resolved_root or resolved_out in resolved_root.parents:
        raise ValueError(
            f"Refusing to stage into repository root or ancestor: {resolved_out}"
        )
    for rel in PROTECTED_REPO_DIRS:
        protected = (resolved_root / rel).resolve()
        if resolved_out == protected or protected in resolved_out.parents:
            raise ValueError(
                f"Refusing to stage into protected directory: {resolved_out}"
            )


def stage_package(repo_root: Path, wasm_path: Path, out_dir: Path) -> None:
    """Assemble the complete self-contained pub.dev package in out_dir."""
    dart_dir = repo_root / "dart"
    cmake_lists = repo_root / "CMakeLists.txt"

    version, major, minor, _ = read_cmake_version(cmake_lists)
    verify_pubspec_version(dart_dir / "pubspec.yaml", version)
    verify_changelog_version(dart_dir / "CHANGELOG.md", version)
    verify_abi_version(dart_dir / "lib" / "src" / "abi_version.dart", major, minor)

    if not wasm_path.is_file():
        raise FileNotFoundError(f"WASM binary not found: {wasm_path}")
    wasm_bytes = wasm_path.read_bytes()
    if len(wasm_bytes) < len(WASM_MAGIC) or not wasm_bytes.startswith(WASM_MAGIC):
        raise ValueError(f"Invalid WebAssembly binary: {wasm_path}")

    validate_out_dir(repo_root, out_dir)

    if out_dir.exists():
        shutil.rmtree(out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)

    # Top-level package files.
    stamp_pubspec(dart_dir / "pubspec.yaml", out_dir / "pubspec.yaml", version)
    shutil.copy2(repo_root / "COPYING.md", out_dir / "LICENSE")
    for name in ("README.md", "CHANGELOG.md", "analysis_options.yaml", ".pubignore"):
        shutil.copy2(dart_dir / name, out_dir / name)

    # Dart package directories.
    for dir_name in ("hook", "lib", "test"):
        shutil.copytree(dart_dir / dir_name, out_dir / dir_name)

    example_dir = dart_dir / "example"
    if example_dir.is_dir():
        shutil.copytree(example_dir, out_dir / "example")

    # Populate staged wasm_bytes.dart with base64-encoded lob_standalone.wasm.
    b64 = base64.b64encode(wasm_bytes).decode("ascii")
    wasm_dart = out_dir / "lib" / "src" / "wasm_bytes.dart"
    wasm_dart.write_text(WASM_BYTES_TEMPLATE.format(b64=b64), encoding="utf-8")

    # Native C++ sources and headers for hook/build.dart staged mode.
    native_source = out_dir / "native" / "source"
    native_source.mkdir(parents=True, exist_ok=True)
    source_dir = repo_root / "source"
    for entry in sorted(source_dir.iterdir()):
        if entry.is_file() and entry.suffix in (".cpp", ".hpp"):
            shutil.copy2(entry, native_source / entry.name)

    native_header = out_dir / "native" / "include" / "lob" / "lob.h"
    native_header.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(repo_root / "include" / "lob" / "lob.h", native_header)

    render_version_hpp(
        source_dir / "version.hpp.in",
        out_dir / "native" / "generated" / "version.hpp",
        version,
    )

    export_hpp = out_dir / "native" / "generated" / "lob" / "lob_export.hpp"
    export_hpp.parent.mkdir(parents=True, exist_ok=True)
    export_hpp.write_text(PORTABLE_LOB_EXPORT_HPP, encoding="utf-8")


def parse_args(argv: list[str]) -> argparse.Namespace:
    """Parse CLI arguments."""
    parser = argparse.ArgumentParser(
        description="Stage a self-contained Dart/Flutter pub.dev package for lob."
    )
    parser.add_argument(
        "--wasm",
        required=True,
        type=Path,
        help="Path to compiled lob_standalone.wasm.",
    )
    parser.add_argument(
        "--out",
        default=Path("build/dart"),
        type=Path,
        help="Output staging directory (default: build/dart).",
    )
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    """Entry point."""
    args = parse_args(sys.argv[1:] if argv is None else argv)
    repo_root = Path(__file__).resolve().parents[2]
    stage_package(repo_root, args.wasm, args.out)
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
