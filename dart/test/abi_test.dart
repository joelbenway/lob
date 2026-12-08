// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

import 'package:lob/src/abi_version.dart';
import 'package:test/test.dart';

void main() {
  group('ABI version compatibility', () {
    test('pre-1.0 requires exact major and minor match', () {
      expect(
        isCompatibleAbi((0, 16, 0), expectedMajor: 0, expectedMinor: 16),
        isTrue,
      );
      expect(
        isCompatibleAbi((0, 16, 5), expectedMajor: 0, expectedMinor: 16),
        isTrue,
      );
      expect(
        isCompatibleAbi((0, 15, 0), expectedMajor: 0, expectedMinor: 16),
        isFalse,
      );
      expect(
        isCompatibleAbi((0, 17, 0), expectedMajor: 0, expectedMinor: 16),
        isFalse,
      );
      expect(
        isCompatibleAbi((1, 0, 0), expectedMajor: 0, expectedMinor: 16),
        isFalse,
      );
    });

    test('post-1.0 allows minor forward compatibility within major', () {
      expect(
        isCompatibleAbi((1, 2, 0), expectedMajor: 1, expectedMinor: 0),
        isTrue,
      );
      expect(
        isCompatibleAbi((1, 0, 0), expectedMajor: 1, expectedMinor: 2),
        isFalse,
      );
      expect(
        isCompatibleAbi((2, 0, 0), expectedMajor: 1, expectedMinor: 0),
        isFalse,
      );
    });

    test('parseSemVer parses valid triples and rejects malformed strings', () {
      expect(parseSemVer('0.16.1'), equals((0, 16, 1)));
      expect(parseSemVer('1.2.3'), equals((1, 2, 3)));
      expect(() => parseSemVer('not-semver'), throwsStateError);
      expect(() => parseSemVer('0.16'), throwsStateError);
      expect(() => parseSemVer('0.16.1-rc1'), throwsStateError);
      expect(() => parseSemVer(''), throwsStateError);
    });

    test(
      'verifyAbiVersion accepts compatible and throws StateError otherwise',
      () {
        expect(() => verifyAbiVersion('0.16.0'), returnsNormally);
        expect(() => verifyAbiVersion('0.16.1'), returnsNormally);
        expect(() => verifyAbiVersion('0.16.99'), returnsNormally);
        expect(() => verifyAbiVersion('not-semver'), throwsStateError);
        expect(() => verifyAbiVersion('0.15.0'), throwsStateError);
        expect(() => verifyAbiVersion('0.17.0'), throwsStateError);
        expect(() => verifyAbiVersion('1.0.0'), throwsStateError);
      },
    );

    test('expectedAbi constants match 0.16', () {
      expect(expectedAbiMajor, equals(0));
      expect(expectedAbiMinor, equals(16));
    });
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
