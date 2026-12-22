#!/usr/bin/env python3
# Copyright (c) 2026  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information
"""Helpers for tag-triggered vcpkg, ConanCenter, and Spack bump PR workflows."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import pathlib
import re
import shutil
import urllib.error
import urllib.request

VCPKG_MANIFEST_URL = (
    "https://raw.githubusercontent.com/microsoft/vcpkg/master/ports/lob/vcpkg.json"
)
VCPKG_VERSIONS_URL = (
    "https://raw.githubusercontent.com/microsoft/vcpkg/master/versions/l-/lob.json"
)
CONAN_CONFIG_URL = (
    "https://raw.githubusercontent.com/conan-io/conan-center-index/"
    "master/recipes/lob/config.yml"
)
SPACK_PACKAGE_URL = (
    "https://raw.githubusercontent.com/spack/spack-packages/"
    "develop/repos/spack_repo/builtin/packages/lob/package.py"
)
RELEASE_URL_TEMPLATE = (
    "https://github.com/joelbenway/lob/archive/refs/tags/v{version}.tar.gz"
)
USER_AGENT = "lob-release-workflow"
CHUNK_SIZE = 65536

CMAKE_VERSION_RE = re.compile(r"(?m)^\s*VERSION\s+(?P<value>\d+\.\d+\.\d+)\s*$")
SEMVER_RE = re.compile(r"\d+\.\d+\.\d+")
SHA256_RE = re.compile(r"^[0-9a-fA-F]{64}$")
SPACK_VERSION_CALL_RE = re.compile(
    r'(?m)^(?P<indent>[ \t]*)version\(\s*["\'](?P<ver>[^"\']+)["\']'
)
YAML_KEY_RE = re.compile(
    r'^\s*(?:"(?P<dq>[^"]+)"|\'(?P<sq>[^\']+)\'|(?P<uq>[^:\s#]+))\s*:(?:\s.*)?$'
)


def verify_tag_matches_cmake(tag_name: str, cmake_text: str) -> str:
    """Validate that a release tag is vX.Y.Z and matches CMakeLists.txt."""
    if not tag_name.startswith("v"):
        raise SystemExit(f"Expected tag starting with 'v', got: {tag_name}")
    tag_version = tag_name[1:]
    if not SEMVER_RE.fullmatch(tag_version):
        raise SystemExit(f"Tag version is not SemVer X.Y.Z: {tag_version}")

    cmake_match = CMAKE_VERSION_RE.search(cmake_text)
    if cmake_match is None:
        raise SystemExit("VERSION not found in CMakeLists.txt")
    cmake_version = cmake_match.group("value")
    if tag_version != cmake_version:
        raise SystemExit(
            f"Tag version ({tag_version}) != CMakeLists.txt ({cmake_version})"
        )
    return tag_version


def check_vcpkg_status(
    version: str,
    manifest_json_bytes: bytes | None,
    versions_json_bytes: bytes | None = None,
) -> tuple[bool, str]:
    """Decide whether to open a vcpkg bump PR for the given version."""
    if manifest_json_bytes is None:
        return (
            False,
            "Port 'lob' not found in microsoft/vcpkg (HTTP 404); initial manual "
            "onboarding PR has not been merged yet. Skipping.",
        )

    manifest = json.loads(manifest_json_bytes.decode("utf-8"))
    upstream_version = (
        manifest.get("version")
        or manifest.get("version-semver")
        or manifest.get("version-string")
    )
    if upstream_version == version:
        return (
            False,
            f"Version {version} is already present in microsoft/vcpkg. Skipping.",
        )

    if versions_json_bytes is not None:
        versions_doc = json.loads(versions_json_bytes.decode("utf-8"))
        for entry in versions_doc.get("versions", []):
            if not isinstance(entry, dict):
                continue
            recorded = (
                entry.get("version")
                or entry.get("version-semver")
                or entry.get("version-string")
            )
            if recorded == version:
                return (
                    False,
                    f"Version {version} is already recorded in microsoft/vcpkg "
                    "version database. Skipping.",
                )

    return (
        True,
        f"microsoft/vcpkg has version {upstream_version!r}; proceeding with {version}.",
    )


def _parse_section_keys(yaml_text: str, section: str) -> set[str]:
    """Parse child mapping keys under a top-level YAML section without PyYAML."""
    section_re = re.compile(
        rf"^{re.escape(section)}\s*:\s*(?P<inline>\{{}})?\s*(?:#.*)?$"
    )
    in_section = False
    found_section = False
    child_indent: int | None = None
    keys: set[str] = set()

    for raw_line in yaml_text.splitlines():
        line = raw_line.rstrip("\r")
        stripped = line.lstrip(" ")
        if not stripped or stripped.startswith("#"):
            continue

        indent = len(line) - len(stripped)
        if not in_section:
            match = section_re.match(line)
            if match is not None:
                found_section = True
                if match.group("inline"):
                    return set()
                in_section = True
            continue

        if indent == 0:
            break
        if child_indent is None:
            child_indent = indent
        if indent < child_indent:
            raise ValueError(f"Invalid indentation under '{section}:' in YAML")
        if indent > child_indent:
            continue

        key_match = YAML_KEY_RE.match(stripped)
        if key_match is not None:
            key = (
                key_match.group("dq")
                or key_match.group("sq")
                or key_match.group("uq")
            )
            if key is not None:
                keys.add(key)

    if not found_section:
        raise ValueError(f"Missing '{section}:' section in YAML")
    return keys


def check_conan_status(
    version: str, config_yml_text: str | None
) -> tuple[bool, str]:
    """Decide whether to open a ConanCenter bump PR for the given version."""
    if config_yml_text is None:
        return (
            False,
            "Recipe 'lob' not found in conan-io/conan-center-index (HTTP 404); "
            "initial manual onboarding PR has not been merged yet. Skipping.",
        )

    existing_versions = _parse_section_keys(config_yml_text, "versions")
    if version in existing_versions:
        return (
            False,
            f"Version {version} is already present in ConanCenter config.yml. "
            "Skipping.",
        )
    return (
        True,
        f"ConanCenter config.yml does not contain {version}; proceeding.",
    )


def _insert_yaml_section_entry(
    existing_text: str | None,
    section: str,
    key: str,
    entry_block: str,
) -> str:
    """Insert a YAML mapping entry under `section:` if not already present."""
    if existing_text is None or not existing_text.strip():
        return f"{section}:\n{entry_block}"

    if key in _parse_section_keys(existing_text, section):
        return existing_text

    section_re = re.compile(
        rf"^({re.escape(section)}\s*:)(?:\s*\{{}})?\s*(#.*)?$"
    )
    lines = existing_text.splitlines()
    out_lines: list[str] = []
    inserted = False
    for line in lines:
        match = section_re.match(line)
        if not inserted and match is not None:
            comment = f" {match.group(2)}" if match.group(2) else ""
            out_lines.append(f"{match.group(1)}{comment}")
            out_lines.extend(entry_block.rstrip("\n").splitlines())
            inserted = True
        else:
            out_lines.append(line)

    if not inserted:
        raise ValueError(f"Missing '{section}:' section in YAML")
    return "\n".join(out_lines) + "\n"


def merge_conan_config(existing_text: str | None, version: str) -> str:
    """Add `version` to ConanCenter config.yml while preserving existing versions."""
    entry = f'  "{version}":\n    folder: all\n'
    return _insert_yaml_section_entry(existing_text, "versions", version, entry)


def merge_conan_data(
    existing_text: str | None, version: str, url: str, sha256: str
) -> str:
    """Add `version` source to ConanCenter conandata.yml while preserving prior ones."""
    entry = (
        f'  "{version}":\n'
        f'    url: "{url}"\n'
        f'    sha256: "{sha256}"\n'
    )
    return _insert_yaml_section_entry(existing_text, "sources", version, entry)


def update_conan_recipe(
    *,
    staged_dir: pathlib.Path,
    target_dir: pathlib.Path,
    version: str,
    sha256: str,
) -> None:
    """Update a ConanCenter recipes/lob directory from staged release files."""
    if not SEMVER_RE.fullmatch(version):
        raise ValueError(f"Expected SemVer X.Y.Z version, got: {version!r}")
    if not SHA256_RE.fullmatch(sha256):
        raise ValueError("--sha256 must be a 64-character hexadecimal digest")
    normalized_sha = sha256.lower()

    target_all = target_dir / "all"
    target_all.mkdir(parents=True, exist_ok=True)

    config_path = target_dir / "config.yml"
    existing_config = (
        config_path.read_text(encoding="utf-8") if config_path.exists() else None
    )
    config_path.write_text(
        merge_conan_config(existing_config, version), encoding="utf-8"
    )

    conandata_path = target_all / "conandata.yml"
    existing_data = (
        conandata_path.read_text(encoding="utf-8") if conandata_path.exists() else None
    )
    url = RELEASE_URL_TEMPLATE.format(version=version)
    conandata_path.write_text(
        merge_conan_data(existing_data, version, url, normalized_sha),
        encoding="utf-8",
    )

    shutil.copyfile(staged_dir / "all" / "conanfile.py", target_all / "conanfile.py")

    target_test_pkg = target_all / "test_package"
    if target_test_pkg.exists():
        shutil.rmtree(target_test_pkg)
    shutil.copytree(
        staged_dir / "all" / "test_package",
        target_test_pkg,
        ignore=shutil.ignore_patterns("__pycache__", "*.pyc"),
    )


def _spack_versions(package_py_text: str) -> set[str]:
    """Extract version strings declared via version(...) in a Spack package.py."""
    return {m.group("ver") for m in SPACK_VERSION_CALL_RE.finditer(package_py_text)}


def check_spack_status(
    version: str, package_py_text: str | None
) -> tuple[bool, str]:
    """Decide whether to open a Spack bump PR for the given version."""
    if package_py_text is None:
        return (
            False,
            "Package 'lob' not found in spack/spack-packages (HTTP 404); "
            "initial manual onboarding PR has not been merged yet. Skipping.",
        )

    if version in _spack_versions(package_py_text):
        return (
            False,
            f"Version {version} is already present in Spack package.py. Skipping.",
        )
    return (
        True,
        f"Spack package.py does not contain {version}; proceeding.",
    )


def merge_spack_package(existing_text: str, version: str, sha256: str) -> str:
    """Insert `version(...)` at the top of the version block in package.py."""
    if not SEMVER_RE.fullmatch(version):
        raise ValueError(f"Expected SemVer X.Y.Z version, got: {version!r}")
    if not SHA256_RE.fullmatch(sha256):
        raise ValueError("--sha256 must be a 64-character hexadecimal digest")
    normalized_sha = sha256.lower()

    if version in _spack_versions(existing_text):
        return existing_text

    match = SPACK_VERSION_CALL_RE.search(existing_text)
    if match is None:
        raise ValueError("No existing version(...) call found in Spack package.py")

    indent = match.group("indent")
    new_line = f'{indent}version("{version}", sha256="{normalized_sha}")\n'
    pos = match.start()
    return existing_text[:pos] + new_line + existing_text[pos:]


def update_spack_package(
    *,
    package_path: pathlib.Path,
    version: str,
    sha256: str,
) -> None:
    """Update a Spack package.py in place with a new release version and SHA-256."""
    existing = package_path.read_text(encoding="utf-8")
    updated = merge_spack_package(existing, version, sha256)
    package_path.write_text(updated, encoding="utf-8")


def compute_hashes(archive_path: pathlib.Path) -> tuple[str, str]:
    """Compute (sha256, sha512) lowercase hex digests for an archive file."""
    sha256 = hashlib.sha256()
    sha512 = hashlib.sha512()
    with archive_path.open("rb") as fh:
        while True:
            chunk = fh.read(CHUNK_SIZE)
            if not chunk:
                break
            sha256.update(chunk)
            sha512.update(chunk)
    return sha256.hexdigest(), sha512.hexdigest()


def fetch_bytes_or_none(url: str) -> bytes | None:
    """Fetch URL content as bytes, returning None on HTTP 404."""
    req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
    try:
        with urllib.request.urlopen(req, timeout=30) as resp:
            return resp.read()
    except urllib.error.HTTPError as exc:
        if exc.code == 404:
            return None
        raise SystemExit(f"Unexpected HTTP {exc.code} from {url}") from exc
    except urllib.error.URLError as exc:
        raise SystemExit(f"Failed to fetch {url}: {exc.reason}") from exc


def write_github_output(
    values: dict[str, str], output_path: pathlib.Path | None = None
) -> None:
    """Append key=value pairs to GITHUB_OUTPUT if configured."""
    target = output_path
    if target is None:
        env_path = os.environ.get("GITHUB_OUTPUT", "").strip()
        if not env_path:
            return
        target = pathlib.Path(env_path)
    with target.open("a", encoding="utf-8") as fh:
        for key, val in values.items():
            fh.write(f"{key}={val}\n")


def _cmd_check_upstream(args: argparse.Namespace) -> int:
    cmake_text = args.cmakelists.read_text(encoding="utf-8")
    version = verify_tag_matches_cmake(args.tag, cmake_text)

    if args.registry == "vcpkg":
        manifest_payload = fetch_bytes_or_none(VCPKG_MANIFEST_URL)
        versions_payload = (
            fetch_bytes_or_none(VCPKG_VERSIONS_URL)
            if manifest_payload is not None
            else None
        )
        should_publish, reason = check_vcpkg_status(
            version, manifest_payload, versions_payload
        )
    elif args.registry == "spack":
        payload = fetch_bytes_or_none(SPACK_PACKAGE_URL)
        text = payload.decode("utf-8") if payload is not None else None
        should_publish, reason = check_spack_status(version, text)
    else:
        payload = fetch_bytes_or_none(CONAN_CONFIG_URL)
        text = payload.decode("utf-8") if payload is not None else None
        should_publish, reason = check_conan_status(version, text)

    val = "true" if should_publish else "false"
    write_github_output({"should_publish": val, "version": version})
    print(reason)
    print(f"should_publish={val}")
    print(f"version={version}")
    return 0


def _cmd_hashes(args: argparse.Namespace) -> int:
    if not args.archive.is_file():
        raise SystemExit(f"Archive not found: {args.archive}")
    sha256, sha512 = compute_hashes(args.archive)
    print(f"sha256={sha256}")
    print(f"sha512={sha512}")
    return 0


def _cmd_update_conan(args: argparse.Namespace) -> int:
    update_conan_recipe(
        staged_dir=args.staged_dir,
        target_dir=args.target_dir,
        version=args.version,
        sha256=args.sha256,
    )
    return 0


def _cmd_update_spack(args: argparse.Namespace) -> int:
    update_spack_package(
        package_path=args.package_py,
        version=args.version,
        sha256=args.sha256,
    )
    return 0


def build_parser() -> argparse.ArgumentParser:
    """Create the CLI argument parser."""
    parser = argparse.ArgumentParser(
        description=(
            "Helpers for vcpkg, ConanCenter, and Spack upstream release bump PRs."
        )
    )
    subparsers = parser.add_subparsers(dest="command", required=True)

    check_p = subparsers.add_parser(
        "check-upstream",
        help="Verify release tag and check if upstream needs an update.",
    )
    check_p.add_argument(
        "--registry",
        required=True,
        choices=["vcpkg", "conan", "spack"],
        help="Target upstream package registry.",
    )
    check_p.add_argument(
        "--tag",
        required=True,
        help="Git release tag (vX.Y.Z).",
    )
    check_p.add_argument(
        "--cmakelists",
        type=pathlib.Path,
        default=pathlib.Path("CMakeLists.txt"),
        help="Path to root CMakeLists.txt.",
    )

    hash_p = subparsers.add_parser(
        "hashes",
        help="Compute SHA-256 and SHA-512 digests for a release tarball.",
    )
    hash_p.add_argument(
        "--archive",
        required=True,
        type=pathlib.Path,
        help="Path to release tarball.",
    )

    conan_p = subparsers.add_parser(
        "update-conan",
        help="Merge staged release recipe into a ConanCenter recipes/lob tree.",
    )
    conan_p.add_argument("--staged-dir", required=True, type=pathlib.Path)
    conan_p.add_argument("--target-dir", required=True, type=pathlib.Path)
    conan_p.add_argument("--version", required=True)
    conan_p.add_argument("--sha256", required=True)

    spack_p = subparsers.add_parser(
        "update-spack",
        help="Insert a new release version into a Spack packages/lob/package.py.",
    )
    spack_p.add_argument("--package-py", required=True, type=pathlib.Path)
    spack_p.add_argument("--version", required=True)
    spack_p.add_argument("--sha256", required=True)

    return parser


def main(argv: list[str] | None = None) -> int:
    """CLI entry point."""
    parser = build_parser()
    args = parser.parse_args(argv)
    if args.command == "check-upstream":
        return _cmd_check_upstream(args)
    if args.command == "hashes":
        return _cmd_hashes(args)
    if args.command == "update-spack":
        return _cmd_update_spack(args)
    return _cmd_update_conan(args)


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
