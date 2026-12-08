// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

import 'dart:io';

import 'package:lob/src/backend_ffi.dart';
import 'package:test/test.dart';

void main() {
  test('native hook compiles lob and exposes LobVersion', () {
    final version = nativeVersion();
    expect(version, matches(RegExp(r'^\d+\.\d+\.\d+$')));

    final cmakeLists = File('../CMakeLists.txt').readAsStringSync();
    final match = RegExp(
      r'^\s*VERSION\s+(\d+\.\d+\.\d+)\s*$',
      multiLine: true,
    ).firstMatch(cmakeLists);
    expect(match, isNotNull);
    expect(version, equals(match!.group(1)));
  });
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
