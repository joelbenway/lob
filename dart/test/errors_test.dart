// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

import 'package:lob/src/api.dart';
import 'package:test/test.dart';

void main() {
  group('LobError and LobErrorCode', () {
    test('every LobErrorCode round-trips through LobError', () {
      for (final codeEnum in LobErrorCode.values) {
        final error = LobError(codeEnum.code);
        expect(error, isA<Exception>());
        expect(error.errorCode, equals(codeEnum));
        expect(error.code, equals(codeEnum.code));
        expect(error.name, equals(codeEnum.cName));
        expect(
          error.message,
          equals('lob: ${codeEnum.cName} (code ${codeEnum.code})'),
        );
        expect(error.toString(), equals('LobError: ${error.message}'));
      }
    });

    test(
      'unknown positive error codes yield UnknownError and null errorCode',
      () {
        final error = LobError(999);
        expect(error.code, equals(999));
        expect(error.errorCode, isNull);
        expect(error.name, equals('UnknownError'));
        expect(error.message, equals('lob: UnknownError (code 999)'));
        expect(
          error.toString(),
          equals('LobError: lob: UnknownError (code 999)'),
        );

        final sentinel = LobError(38);
        expect(sentinel.errorCode, isNull);
        expect(sentinel.name, equals('UnknownError'));
      },
    );

    test('negative error codes yield UnknownError and null errorCode', () {
      final error = LobError(-1);
      expect(error.code, equals(-1));
      expect(error.errorCode, isNull);
      expect(error.name, equals('UnknownError'));
      expect(error.message, equals('lob: UnknownError (code -1)'));
    });

    test('value objects implement value equality, hashCode, and toString', () {
      const f1 = ForwardRow(
        rangeFt: 300,
        rangeYds: 100.0,
        velocityFps: 2500.5,
        energyFtLbs: 1942,
        elevationInch: -1.5,
        deflectionInch: 0.75,
        timeOfFlightSec: 0.115,
        mach: 2.24,
      );
      const f2 = ForwardRow(
        rangeFt: 300,
        rangeYds: 100.0,
        velocityFps: 2500.5,
        energyFtLbs: 1942,
        elevationInch: -1.5,
        deflectionInch: 0.75,
        timeOfFlightSec: 0.115,
        mach: 2.24,
      );
      expect(f1, equals(f2));
      expect(f1.hashCode, equals(f2.hashCode));
      expect(f1.toString(), contains('ForwardRow('));

      const i1 = InverseRow(
        rangeFt: 1500,
        rangeYds: 500.0,
        velocityFps: 1900.25,
        energyFtLbs: 1120,
        elevationMoa: 10.25,
        deflectionMoa: 2.5,
        timeOfFlightSec: 0.68,
        mach: 1.70,
      );
      const i2 = InverseRow(
        rangeFt: 1500,
        rangeYds: 500.0,
        velocityFps: 1900.25,
        energyFtLbs: 1120,
        elevationMoa: 10.25,
        deflectionMoa: 2.5,
        timeOfFlightSec: 0.68,
        mach: 1.70,
      );
      expect(i1, equals(i2));
      expect(i1.hashCode, equals(i2.hashCode));
      expect(i1.toString(), contains('InverseRow('));

      const w1 = WindPoint(rangeFt: 0, headingDeg: 90, speedMph: 10);
      const w2 = WindPoint(
        rangeFt: 0,
        headingDeg: 90,
        speedMph: 10,
        heightFt: null,
      );
      const w3 = WindPoint(
        rangeFt: 0,
        headingDeg: 90,
        speedMph: 10,
        heightFt: 5.0,
      );
      expect(w1, equals(w2));
      expect(w1.hashCode, equals(w2.hashCode));
      expect(w1, isNot(equals(w3)));
      expect(w1.toString(), contains('WindPoint('));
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
