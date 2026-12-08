// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

@TestOn('browser')
library;

import 'package:lob/lob.dart';
import 'package:test/test.dart';

void main() {
  // Single self-contained cold-start test so test ordering/shuffling cannot
  // initialize the singleton WebAssembly runtime before premature-use checks.
  test(
    'cold-start premature use throws, then concurrent initializeLob succeeds',
    () async {
      final mentionsInitialize = isA<StateError>().having(
        (e) => e.message,
        'message',
        contains('initializeLob()'),
      );

      expect(version, throwsA(mentionsInitialize));
      expect(Builder.new, throwsA(mentionsInitialize));
      expect(() => moaToMil(1.0), throwsA(mentionsInitialize));

      await Future.wait<void>([
        initializeLob(),
        initializeLob(),
        initializeLob(),
      ]);

      expect(version(), matches(RegExp(r'^\d+\.\d+\.\d+$')));

      // Subsequent call after completion is idempotent.
      await initializeLob();
    },
  );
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
