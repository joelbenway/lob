// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

/// Maximum unsigned 16-bit integer value (`0xFFFF`).
const int uint16Max = 0xFFFF;

/// Maximum unsigned 32-bit integer value (`0xFFFFFFFF`).
const int uint32Max = 0xFFFFFFFF;

/// Number of precomputed cubic spline coefficients expected by the solver.
const int splineCoefCount = 60;

/// Validates that [value] is finite and returns it as a `double`.
///
/// Throws an [ArgumentError] if [value] is `NaN` or infinite.
double requireFiniteDouble(num value, String name) {
  final result = value.toDouble();
  if (!result.isFinite) {
    throw ArgumentError.value(value, name, 'must be a finite number');
  }
  return result;
}

/// Validates that [value] lies within `0..65535` (`uint16_t`).
///
/// Throws a [RangeError] if [value] is outside `0..65535`.
int requireUint16(int value, String name) {
  if (value < 0 || value > uint16Max) {
    throw RangeError.range(value, 0, uint16Max, name);
  }
  return value;
}

/// Validates and converts an iterable of ranges to strictly ascending whole
/// feet within `0..0xFFFFFFFF`.
///
/// When [yards] is `true`, each entry is checked to be finite and non-negative,
/// scaled by `3.0`, rounded with `(scaled + 0.5).floor()`, and verified against
/// [uint32Max]. When [yards] is `false`, each entry must be an [int] within
/// `0..uint32Max`.
List<int> rangesToFeet(Iterable<num> values, {required bool yards}) {
  final feet = <int>[];
  var previous = -1;
  var index = 0;

  for (final value in values) {
    final label = 'ranges[$index]';
    final int rangeFt;

    if (yards) {
      final yardsVal = requireFiniteDouble(value, label);
      if (yardsVal < 0) {
        throw ArgumentError.value(value, label, 'must be non-negative');
      }
      final scaled = yardsVal * 3.0;
      if (!scaled.isFinite) {
        throw ArgumentError.value(value, label, 'is out of range');
      }
      // Guard before calling .floor(), which throws UnsupportedError on doubles
      // exceeding 64-bit integer range.
      if (scaled + 0.5 >= uint32Max + 1.0) {
        throw RangeError.value(value, label, 'exceeds uint32 max range');
      }
      rangeFt = (scaled + 0.5).floor();
      if (rangeFt > uint32Max) {
        throw RangeError.value(value, label, 'exceeds uint32 max range');
      }
    } else {
      if (value is! int) {
        throw ArgumentError.value(value, label, 'must be an integer');
      }
      if (value < 0 || value > uint32Max) {
        throw RangeError.range(value, 0, uint32Max, label);
      }
      rangeFt = value;
    }

    if (rangeFt <= previous) {
      throw ArgumentError.value(
        value,
        label,
        'ranges must be strictly ascending',
      );
    }
    previous = rangeFt;
    feet.add(rangeFt);
    index++;
  }

  return feet;
}

/// Validates that all elements of [values] are finite and returns them as
/// `double`s.
List<double> validateFloatList(Iterable<num> values, String name) {
  final result = <double>[];
  var index = 0;
  for (final value in values) {
    result.add(requireFiniteDouble(value, '$name[$index]'));
    index++;
  }
  return result;
}

/// Validates that [a] and [b] have the same length.
///
/// Throws an [ArgumentError] if their lengths differ.
void requireEqualLength(
  List<Object?> a,
  List<Object?> b,
  String aName,
  String bName,
) {
  if (a.length != b.length) {
    throw ArgumentError(
      '$aName and $bName must have equal length (${a.length} != ${b.length})',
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
