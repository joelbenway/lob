#!/usr/bin/env python3
# Copyright (c) 2026  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information
"""Stage the lob vcpkg port in local overlay or release PR mode."""

from __future__ import annotations

import argparse
import hashlib
import json
import pathlib
import re
import shutil

SCRIPT_DIR = pathlib.Path(__file__).resolve().parent
REPO_ROOT = SCRIPT_DIR.parents[1]
TEMPLATE_DIR = SCRIPT_DIR / "ports" / "lob"

VERSION_RE = re.compile(r"(?m)^\s*VERSION\s+(?P<value>\d+\.\d+\.\d+)\s*$")
SEMVER_RE = re.compile(r"^\d+\.\d+\.\d+$")
SHA512_RE = re.compile(r"^[0-9a-fA-F]{128}$")
LOCAL_INPUTS = ("CMakeLists.txt", "COPYING.md", "cmake", "include", "source")
VCPKG_FROM_GITHUB_RE = re.compile(
    r"vcpkg_from_github\([^)]*\)", re.MULTILINE | re.DOTALL
)
PORTFILE_SHA512_RE = re.compile(r"(SHA512\s+)[0-9a-fA-F]{128}")
TEMPLATE_NOTE_RE = re.compile(
    r"# Template portfile for microsoft/vcpkg\.\n(?:#.*\n)*\n"
)


def read_project_version(cmakelists_path: pathlib.Path) -> str:
    """Read PROJECT_VERSION from the root CMakeLists.txt."""
    text = cmakelists_path.read_text(encoding="utf-8")
    match = VERSION_RE.search(text)
    if match is None:
        raise ValueError(f"Could not find PROJECT VERSION in {cmakelists_path}")
    return match.group("value")


def validate_sha512(sha512: str | None) -> str:
    """Validate and normalize a 128-character hexadecimal SHA-512 digest."""
    if sha512 is None or not SHA512_RE.fullmatch(sha512) or sha512 == "0" * 128:
        raise ValueError(
            "--sha512 must be a non-zero 128-character hexadecimal digest in "
            "release mode"
        )
    return sha512.lower()


def compute_workspace_fingerprint(repo_root: pathlib.Path = REPO_ROOT) -> str:
    """Compute a deterministic SHA-256 fingerprint over local build/source inputs."""
    digest = hashlib.sha256()
    for rel in LOCAL_INPUTS:
        entry = repo_root / rel
        if entry.is_file():
            files = [entry]
        elif entry.is_dir():
            files = sorted(
                p
                for p in entry.rglob("*")
                if p.is_file()
                and "__pycache__" not in p.parts
                and p.suffix != ".pyc"
            )
        else:
            continue
        for file_path in files:
            rel_posix = file_path.relative_to(repo_root).as_posix().encode("utf-8")
            digest.update(rel_posix + b"\0")
            digest.update(file_path.read_bytes() + b"\0")
    return digest.hexdigest()


def render_portfile(
    template: str,
    *,
    mode: str,
    sha512: str | None,
    workspace_fingerprint: str | None = None,
) -> str:
    """Render portfile.cmake for local workspace or release GitHub tarball mode."""
    cleaned = TEMPLATE_NOTE_RE.sub("", template, count=1)
    if mode == "local":
        source_path = REPO_ROOT.as_posix()
        rendered, count = VCPKG_FROM_GITHUB_RE.subn(
            f'set(SOURCE_PATH "{source_path}")',
            cleaned,
            count=1,
        )
        if count != 1:
            raise ValueError("Template portfile.cmake is missing vcpkg_from_github()")
        fingerprint = workspace_fingerprint or compute_workspace_fingerprint()
        return f"# workspace-source-sha256: {fingerprint}\n{rendered}"

    normalized_sha = validate_sha512(sha512)
    rendered, count = PORTFILE_SHA512_RE.subn(
        rf"\g<1>{normalized_sha}",
        cleaned,
        count=1,
    )
    if count != 1:
        raise ValueError("Template portfile.cmake is missing SHA512 placeholder")
    return rendered


def render_manifest(template_path: pathlib.Path, version: str) -> str:
    """Render vcpkg.json with the target version."""
    manifest = json.loads(template_path.read_text(encoding="utf-8"))
    manifest["version"] = version
    return json.dumps(manifest, indent=2) + "\n"


def stage_port(
    *,
    mode: str,
    out_dir: pathlib.Path,
    version: str | None,
    sha512: str | None,
) -> pathlib.Path:
    """Stage vcpkg port files into <out_dir>/lob/."""
    resolved_version = version or read_project_version(REPO_ROOT / "CMakeLists.txt")
    if not SEMVER_RE.fullmatch(resolved_version):
        raise ValueError(
            f"--version must be SemVer X.Y.Z, got: {resolved_version!r}"
        )
    portfile_template = (TEMPLATE_DIR / "portfile.cmake").read_text(encoding="utf-8")
    rendered_portfile = render_portfile(portfile_template, mode=mode, sha512=sha512)
    rendered_manifest = render_manifest(TEMPLATE_DIR / "vcpkg.json", resolved_version)

    port_dir = out_dir / "lob"
    port_dir.mkdir(parents=True, exist_ok=True)
    (port_dir / "vcpkg.json").write_text(rendered_manifest, encoding="utf-8")
    (port_dir / "portfile.cmake").write_text(rendered_portfile, encoding="utf-8")
    shutil.copyfile(TEMPLATE_DIR / "usage", port_dir / "usage")
    return port_dir


def build_parser() -> argparse.ArgumentParser:
    """Create the CLI argument parser."""
    parser = argparse.ArgumentParser(
        description="Stage the lob vcpkg port for local CI or upstream release PRs."
    )
    parser.add_argument(
        "--mode",
        required=True,
        choices=["local", "release"],
        help="Staging mode: 'local' uses workspace source; 'release' sets SHA512.",
    )
    parser.add_argument(
        "--out-dir",
        required=True,
        type=pathlib.Path,
        help="Output directory where the lob/ port folder will be written.",
    )
    parser.add_argument(
        "--version",
        default=None,
        help="Package version (defaults to PROJECT_VERSION from CMakeLists.txt).",
    )
    parser.add_argument(
        "--sha512",
        default=None,
        help="128-char hex SHA-512 of release archive (required in release mode).",
    )
    return parser


def main(argv: list[str] | None = None) -> int:
    """CLI entry point."""
    parser = build_parser()
    args = parser.parse_args(argv)
    try:
        stage_port(
            mode=args.mode,
            out_dir=args.out_dir,
            version=args.version,
            sha512=args.sha512,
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
