// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

import 'package:lob/src/api.dart';
import 'package:lob/src/validation.dart';
import 'package:test/test.dart';

void main() {
  group('validation helpers', () {
    test('requireFiniteDouble accepts finite nums and rejects non-finite', () {
      expect(requireFiniteDouble(0, 'x'), equals(0.0));
      expect(requireFiniteDouble(-42, 'x'), equals(-42.0));
      expect(requireFiniteDouble(3.5, 'x'), equals(3.5));

      expect(() => requireFiniteDouble(double.nan, 'x'), throwsArgumentError);
      expect(
        () => requireFiniteDouble(double.infinity, 'x'),
        throwsArgumentError,
      );
      expect(
        () => requireFiniteDouble(double.negativeInfinity, 'x'),
        throwsArgumentError,
      );
    });

    test('requireUint16 enforces 0..65535', () {
      expect(requireUint16(0, 'v'), equals(0));
      expect(requireUint16(65535, 'v'), equals(65535));
      expect(() => requireUint16(-1, 'v'), throwsRangeError);
      expect(() => requireUint16(65536, 'v'), throwsRangeError);
    });

    test(
      'rangesToFeet converts yards to feet and enforces ascending order',
      () {
        expect(rangesToFeet([0, 100, 200], yards: true), equals([0, 300, 600]));
        expect(rangesToFeet([0, 0.5, 100.5], yards: true), equals([0, 2, 302]));
        expect(rangesToFeet([], yards: true), isEmpty);

        // Distinct yard values rounding to identical whole feet must throw
        expect(
          () => rangesToFeet([100.0, 100.1], yards: true),
          throwsArgumentError,
        );
        expect(() => rangesToFeet([-0.1], yards: true), throwsArgumentError);
        expect(
          () => rangesToFeet([double.nan], yards: true),
          throwsArgumentError,
        );
        expect(
          () => rangesToFeet([double.infinity], yards: true),
          throwsArgumentError,
        );
        expect(() => rangesToFeet([1e308], yards: true), throwsArgumentError);
        expect(() => rangesToFeet([1e100], yards: true), throwsArgumentError);
        expect(
          () => rangesToFeet([0xFFFFFFFF / 3 + 1], yards: true),
          throwsRangeError,
        );
      },
    );

    test('rangesToFeet in feet enforces int 0..uint32Max and ascending', () {
      expect(rangesToFeet([], yards: false), isEmpty);
      expect(
        rangesToFeet([0, 300, uint32Max], yards: false),
        equals([0, 300, uint32Max]),
      );

      expect(() => rangesToFeet([-1], yards: false), throwsRangeError);
      expect(() => rangesToFeet([100, 100], yards: false), throwsArgumentError);
      expect(() => rangesToFeet([200, 100], yards: false), throwsArgumentError);
      expect(() => rangesToFeet([0x100000000], yards: false), throwsRangeError);
      expect(() => rangesToFeet([100.5], yards: false), throwsArgumentError);
    });

    test('validateFloatList and requireEqualLength validate sequences', () {
      expect(validateFloatList([1, 2.5, -3], 'vals'), equals([1.0, 2.5, -3.0]));
      expect(validateFloatList([], 'vals'), isEmpty);
      expect(
        () => validateFloatList([1.0, double.nan], 'vals'),
        throwsArgumentError,
      );

      expect(
        () => requireEqualLength([1, 2], [3, 4], 'a', 'b'),
        returnsNormally,
      );
      expect(
        () => requireEqualLength([1, 2], [3], 'a', 'b'),
        throwsArgumentError,
      );
    });

    test('ClockAngle.fromHour maps 1..12 and rejects out of range', () {
      expect(ClockAngle.fromHour(1), equals(ClockAngle.i));
      expect(ClockAngle.fromHour(6), equals(ClockAngle.vi));
      expect(ClockAngle.fromHour(12), equals(ClockAngle.xii));
      expect(() => ClockAngle.fromHour(0), throwsRangeError);
      expect(() => ClockAngle.fromHour(13), throwsRangeError);
      expect(() => ClockAngle.fromHour(-1), throwsRangeError);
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
