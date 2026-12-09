// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

/// Expected major ABI version matching `CMakeLists.txt`.
const int expectedAbiMajor = 0;

/// Expected minor ABI version matching `CMakeLists.txt`.
const int expectedAbiMinor = 16;

final RegExp _semVerPattern = RegExp(
  r'^(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)$',
);

/// Parses a `major.minor.patch` semantic version string.
///
/// Throws a [StateError] if [version] is not a valid `major.minor.patch`
/// triple.
(int, int, int) parseSemVer(String version) {
  final match = _semVerPattern.firstMatch(version);
  if (match == null) {
    throw StateError('lob: invalid SemVer version string "$version"');
  }
  final major = int.tryParse(match.group(1)!);
  final minor = int.tryParse(match.group(2)!);
  final patch = int.tryParse(match.group(3)!);
  if (major == null || minor == null || patch == null) {
    throw StateError('lob: invalid SemVer version string "$version"');
  }
  return (major, minor, patch);
}

/// Returns whether [actual] satisfies the SemVer ABI compatibility policy
/// for [expectedMajor] and [expectedMinor].
///
/// Pre-1.0 (`0.Y.x`) requires exact `major` and `minor` equality; post-1.0
/// allows any `minor >= expectedMinor` within the same `major` epoch.
bool isCompatibleAbi(
  (int, int, int) actual, {
  int expectedMajor = expectedAbiMajor,
  int expectedMinor = expectedAbiMinor,
}) {
  final (major, minor, _) = actual;
  if (expectedMajor == 0) {
    return major == 0 && minor == expectedMinor;
  }
  return major == expectedMajor && minor >= expectedMinor;
}

/// Verifies that [actualVersion] satisfies the expected ABI epoch.
///
/// Throws a [StateError] if [actualVersion] is malformed or incompatible.
void verifyAbiVersion(
  String actualVersion, {
  int expectedMajor = expectedAbiMajor,
  int expectedMinor = expectedAbiMinor,
}) {
  final actual = parseSemVer(actualVersion);
  if (!isCompatibleAbi(
    actual,
    expectedMajor: expectedMajor,
    expectedMinor: expectedMinor,
  )) {
    final requirement = expectedMajor == 0
        ? '$expectedMajor.$expectedMinor.x'
        : '>=$expectedMajor.$expectedMinor.0, <${expectedMajor + 1}.0.0';
    throw StateError(
      'lob: incompatible native library version "$actualVersion" '
      '(expected $requirement)',
    );
  }
}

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
