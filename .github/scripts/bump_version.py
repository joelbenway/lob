#!/usr/bin/env python3
# Copyright (c) 2026  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information
"""Bump the lob version across CMake, Dart, Python, and WASM metadata."""

from __future__ import annotations

import argparse
import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]

SEMVER_RE = re.compile(r"^(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)$")
CMAKE_VERSION_RE = re.compile(
    r"(?m)^([ \t]*VERSION[ \t]+)([0-9]+\.[0-9]+\.[0-9]+)([ \t]*)$"
)
PUBSPEC_VERSION_RE = re.compile(
    r"(?m)^(version:[ \t]+)([0-9]+\.[0-9]+\.[0-9]+)([ \t]*(?:#.*)?)$"
)
ABI_MAJOR_RE = re.compile(
    r"(?m)^(const[ \t]+int[ \t]+expectedAbiMajor[ \t]*=[ \t]*)([0-9]+)([ \t]*;)$"
)
ABI_MINOR_RE = re.compile(
    r"(?m)^(const[ \t]+int[ \t]+expectedAbiMinor[ \t]*=[ \t]*)([0-9]+)([ \t]*;)$"
)
PY_ABI_RE = re.compile(
    r"(?m)^(EXPECTED_ABI_VERSION:[ \t]*tuple\[int,[ \t]*int\][ \t]*=[ \t]*\()"
    r"([0-9]+),[ \t]*([0-9]+)(\))$"
)
WASM_ABI_MAJOR_RE = re.compile(
    r"(?m)^(const[ \t]+EXPECTED_ABI_MAJOR[ \t]*=[ \t]*)([0-9]+)([ \t]*;)$"
)
WASM_ABI_MINOR_RE = re.compile(
    r"(?m)^(const[ \t]+EXPECTED_ABI_MINOR[ \t]*=[ \t]*)([0-9]+)([ \t]*;)$"
)
CHANGELOG_HEADING_RE = re.compile(r"(?m)^##[ \t]+(.+?)[ \t]*$")


def parse_semver(version: str) -> tuple[int, int, int]:
    """Validate and split a strict X.Y.Z semantic version string."""
    match = SEMVER_RE.fullmatch(version)
    if match is None:
        raise ValueError(f"Expected SemVer X.Y.Z (no leading 'v'), got: {version!r}")
    return int(match.group(1)), int(match.group(2)), int(match.group(3))


def _replace_exactly_once(
    pattern: re.Pattern[str], replacement: str, text: str, label: str
) -> str:
    match_count = len(list(pattern.finditer(text)))
    if match_count != 1:
        raise ValueError(f"Expected exactly one {label} match, found {match_count}")
    return pattern.sub(replacement, text, count=1)


def update_cmakelists(text: str, version: str) -> str:
    """Update project VERSION in CMakeLists.txt."""
    return _replace_exactly_once(
        CMAKE_VERSION_RE,
        rf"\g<1>{version}\g<3>",
        text,
        "CMakeLists.txt VERSION",
    )


def update_pubspec(text: str, version: str) -> str:
    """Update version in dart/pubspec.yaml."""
    return _replace_exactly_once(
        PUBSPEC_VERSION_RE,
        rf"\g<1>{version}\g<3>",
        text,
        "dart/pubspec.yaml version",
    )


def update_abi_version(text: str, major: int, minor: int) -> str:
    """Update expectedAbiMajor and expectedAbiMinor in abi_version.dart."""
    updated = _replace_exactly_once(
        ABI_MAJOR_RE,
        rf"\g<1>{major}\g<3>",
        text,
        "expectedAbiMajor",
    )
    return _replace_exactly_once(
        ABI_MINOR_RE,
        rf"\g<1>{minor}\g<3>",
        updated,
        "expectedAbiMinor",
    )


def update_python_abi_version(text: str, major: int, minor: int) -> str:
    """Update EXPECTED_ABI_VERSION tuple in python/src/lob_ballistics/_ffi.py."""
    return _replace_exactly_once(
        PY_ABI_RE,
        rf"\g<1>{major}, {minor}\g<4>",
        text,
        "EXPECTED_ABI_VERSION",
    )


def update_wasm_abi_version(text: str, major: int, minor: int) -> str:
    """Update EXPECTED_ABI_MAJOR and EXPECTED_ABI_MINOR in wasm/index.mjs."""
    updated = _replace_exactly_once(
        WASM_ABI_MAJOR_RE,
        rf"\g<1>{major}\g<3>",
        text,
        "EXPECTED_ABI_MAJOR",
    )
    return _replace_exactly_once(
        WASM_ABI_MINOR_RE,
        rf"\g<1>{minor}\g<3>",
        updated,
        "EXPECTED_ABI_MINOR",
    )


def update_changelog(
    text: str, version: str, note: str | None = None
) -> str:
    """Prepend a release heading to dart/CHANGELOG.md if not already present."""
    match = CHANGELOG_HEADING_RE.search(text)
    if match is not None:
        top_heading = match.group(1)
        if re.fullmatch(rf"\[?{re.escape(version)}\]?(?:\s+.*)?", top_heading):
            if note is not None and note.strip():
                next_heading = CHANGELOG_HEADING_RE.search(text, match.end())
                section_end = (
                    next_heading.start() if next_heading is not None else len(text)
                )
                section_body = text[match.end():section_end]
                expected_lines = f"- {note.strip()}".splitlines()
                section_lines = section_body.splitlines()
                n = len(expected_lines)
                found = any(
                    section_lines[i:i + n] == expected_lines
                    for i in range(len(section_lines) - n + 1)
                )
                if not found:
                    raise ValueError(
                        f"dart/CHANGELOG.md already has top heading {version!r}; "
                        "cannot apply a different --changelog note"
                    )
            return text

    bullet = (
        note.strip()
        if note is not None and note.strip()
        else (
            f"Release {version}. See "
            f"https://github.com/joelbenway/lob/releases/tag/v{version}."
        )
    )
    entry = f"## {version}\n\n- {bullet}\n\n"
    return entry + text.lstrip("\n")


def bump_version(
    *,
    repo_root: pathlib.Path,
    version: str,
    note: str | None = None,
    dry_run: bool = False,
) -> list[pathlib.Path]:
    """Update version metadata files in repo_root and return changed paths."""
    major, minor, _ = parse_semver(version)

    targets: list[tuple[pathlib.Path, str]] = []

    cmake_path = repo_root / "CMakeLists.txt"
    cmake_old = cmake_path.read_text(encoding="utf-8")
    cmake_new = update_cmakelists(cmake_old, version)
    if cmake_new != cmake_old:
        targets.append((cmake_path, cmake_new))

    pubspec_path = repo_root / "dart" / "pubspec.yaml"
    pubspec_old = pubspec_path.read_text(encoding="utf-8")
    pubspec_new = update_pubspec(pubspec_old, version)
    if pubspec_new != pubspec_old:
        targets.append((pubspec_path, pubspec_new))

    abi_path = repo_root / "dart" / "lib" / "src" / "abi_version.dart"
    abi_old = abi_path.read_text(encoding="utf-8")
    abi_new = update_abi_version(abi_old, major, minor)
    if abi_new != abi_old:
        targets.append((abi_path, abi_new))

    py_abi_path = repo_root / "python" / "src" / "lob_ballistics" / "_ffi.py"
    if py_abi_path.exists():
        py_abi_old = py_abi_path.read_text(encoding="utf-8")
        py_abi_new = update_python_abi_version(py_abi_old, major, minor)
        if py_abi_new != py_abi_old:
            targets.append((py_abi_path, py_abi_new))

    wasm_abi_path = repo_root / "wasm" / "index.mjs"
    if wasm_abi_path.exists():
        wasm_abi_old = wasm_abi_path.read_text(encoding="utf-8")
        wasm_abi_new = update_wasm_abi_version(wasm_abi_old, major, minor)
        if wasm_abi_new != wasm_abi_old:
            targets.append((wasm_abi_path, wasm_abi_new))

    changelog_path = repo_root / "dart" / "CHANGELOG.md"
    changelog_old = changelog_path.read_text(encoding="utf-8")
    changelog_new = update_changelog(changelog_old, version, note=note)
    if changelog_new != changelog_old:
        targets.append((changelog_path, changelog_new))

    if not dry_run:
        for path, content in targets:
            path.write_text(content, encoding="utf-8")

    return [path for path, _ in targets]


def build_parser() -> argparse.ArgumentParser:
    """Create the CLI argument parser."""
    parser = argparse.ArgumentParser(
        description=(
            "Bump lob version in CMakeLists.txt, dart/pubspec.yaml, "
            "dart/lib/src/abi_version.dart, python/src/lob_ballistics/_ffi.py, "
            "wasm/index.mjs, and dart/CHANGELOG.md."
        )
    )
    parser.add_argument("version", help="New SemVer version (X.Y.Z, no leading 'v').")
    parser.add_argument(
        "--changelog",
        default=None,
        help="Optional bullet text for the new dart/CHANGELOG.md entry.",
    )
    parser.add_argument(
        "--repo-root",
        type=pathlib.Path,
        default=REPO_ROOT,
        help="Repository root directory (defaults to this repo).",
    )
    parser.add_argument(
        "--dry-run",
        action="store_true",
        help="Print files that would be updated without modifying them.",
    )
    return parser


def main(argv: list[str] | None = None) -> int:
    """CLI entry point."""
    parser = build_parser()
    args = parser.parse_args(argv)
    try:
        changed = bump_version(
            repo_root=args.repo_root,
            version=args.version,
            note=args.changelog,
            dry_run=args.dry_run,
        )
    except ValueError as exc:
        parser.error(str(exc))

    action = "Would update" if args.dry_run else "Updated"
    if not changed:
        print(f"Already at {args.version}; no files changed.")
        return 0
    for path in changed:
        try:
            display = path.relative_to(args.repo_root)
        except ValueError:
            display = path
        print(f"{action}: {display}")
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
