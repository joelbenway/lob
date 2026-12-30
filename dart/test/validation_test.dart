// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

import 'package:lob/lob.dart';
import 'package:lob/src/validation.dart';
import 'package:test/test.dart';

void main() {
  setUpAll(() async => await initializeLob());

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

  group('Builder validation', () {
    test('all 31 scalar double setters reject NaN and +/-Infinity', () {
      final builder = Builder();
      try {
        final setters = <String, Builder Function(double)>{
          'ballisticCoefficientPsi': builder.ballisticCoefficientPsi,
          'diameterInch': builder.diameterInch,
          'meplatDiameterInch': builder.meplatDiameterInch,
          'baseDiameterInch': builder.baseDiameterInch,
          'lengthInch': builder.lengthInch,
          'noseLengthInch': builder.noseLengthInch,
          'tailLengthInch': builder.tailLengthInch,
          'ogiveRtR': builder.ogiveRtR,
          'massGrains': builder.massGrains,
          'initialVelocityFps': builder.initialVelocityFps,
          'opticHeightInches': builder.opticHeightInches,
          'opticLateralOffsetInches': builder.opticLateralOffsetInches,
          'twistInchesPerTurn': builder.twistInchesPerTurn,
          'zeroAngleMoa': builder.zeroAngleMoa,
          'zeroAzimuthMoa': builder.zeroAzimuthMoa,
          'zeroDistanceYds': builder.zeroDistanceYds,
          'zeroImpactHeightInches': builder.zeroImpactHeightInches,
          'altitudeOfFiringSiteFt': builder.altitudeOfFiringSiteFt,
          'airPressureInHg': builder.airPressureInHg,
          'altitudeOfBarometerFt': builder.altitudeOfBarometerFt,
          'temperatureDegF': builder.temperatureDegF,
          'altitudeOfThermometerFt': builder.altitudeOfThermometerFt,
          'relativeHumidityPercent': builder.relativeHumidityPercent,
          'windHeadingDeg': builder.windHeadingDeg,
          'windOriginDeg': builder.windOriginDeg,
          'windSpeedFps': builder.windSpeedFps,
          'windSpeedMph': builder.windSpeedMph,
          'windShearExponent': builder.windShearExponent,
          'azimuthDeg': builder.azimuthDeg,
          'latitudeDeg': builder.latitudeDeg,
          'rangeAngleDeg': builder.rangeAngleDeg,
          'maximumTime': builder.maximumTime,
        };
        expect(setters, hasLength(32));

        const nonFinite = [
          double.nan,
          double.infinity,
          double.negativeInfinity,
        ];
        for (final entry in setters.entries) {
          for (final bad in nonFinite) {
            expect(
              () => entry.value(bad),
              throwsArgumentError,
              reason: '${entry.key}($bad)',
            );
          }
        }
      } finally {
        builder.dispose();
      }
    });

    test('uint16 setters enforce 0..65535 bounds', () {
      final builder = Builder();
      try {
        final setters = <String, Builder Function(int)>{
          'minimumSpeed': builder.minimumSpeed,
          'minimumEnergy': builder.minimumEnergy,
          'stepSize': builder.stepSize,
        };
        for (final entry in setters.entries) {
          expect(entry.value(0), same(builder), reason: '${entry.key}(0)');
          expect(
            entry.value(65535),
            same(builder),
            reason: '${entry.key}(65535)',
          );
          expect(
            () => entry.value(-1),
            throwsRangeError,
            reason: '${entry.key}(-1)',
          );
          expect(
            () => entry.value(65536),
            throwsRangeError,
            reason: '${entry.key}(65536)',
          );
        }
      } finally {
        builder.dispose();
      }
    });

    test('array and spline setters enforce lengths and finite elements', () {
      final builder = Builder();
      try {
        expect(
          () => builder.machVsDragTable(const [1.0, 2.0], const [0.2]),
          throwsArgumentError,
        );
        expect(
          () => builder.machVsDragTable(const [1.0], const [0.2, 0.3]),
          throwsArgumentError,
        );
        expect(
          () => builder.machVsDragTable(const [double.nan], const [0.2]),
          throwsArgumentError,
        );
        expect(
          () => builder.machVsDragTable(const [1.0], const [double.infinity]),
          throwsArgumentError,
        );

        expect(
          () => builder.bcVelocityBands(const [2000, 3000], const [0.24]),
          throwsArgumentError,
        );
        expect(
          () => builder.bcVelocityBands(const [2000], const [0.24, 0.25]),
          throwsArgumentError,
        );
        expect(
          () => builder.bcVelocityBands(const [double.nan], const [0.24]),
          throwsArgumentError,
        );
        expect(
          () => builder.bcVelocityBands(const [2000], const [double.infinity]),
          throwsArgumentError,
        );

        expect(
          () => builder.splineCoefficients(List<double>.filled(59, 0.1)),
          throwsArgumentError,
        );
        expect(
          () => builder.splineCoefficients(List<double>.filled(61, 0.1)),
          throwsArgumentError,
        );
        expect(
          () => builder.splineCoefficients([
            double.nan,
            ...List<double>.filled(59, 0.1),
          ]),
          throwsArgumentError,
        );
        expect(
          () => builder.splineCoefficients([
            ...List<double>.filled(59, 0.1),
            double.negativeInfinity,
          ]),
          throwsArgumentError,
        );
      } finally {
        builder.dispose();
      }
    });

    test(
      'windProfile rejects non-finite coordinates and explicit NaN height',
      () {
        final builder = Builder();
        try {
          expect(
            () => builder.windProfile(const [
              WindPoint(rangeFt: double.nan, originDeg: 90, speedMph: 10),
            ]),
            throwsArgumentError,
          );
          expect(
            () => builder.windProfile(const [
              WindPoint(rangeFt: 0, originDeg: double.infinity, speedMph: 10),
            ]),
            throwsArgumentError,
          );
          expect(
            () => builder.windProfile(const [
              WindPoint(
                rangeFt: 0,
                originDeg: 90,
                speedMph: double.negativeInfinity,
              ),
            ]),
            throwsArgumentError,
          );
          expect(
            () => builder.windProfile(const [
              WindPoint(
                rangeFt: 0,
                originDeg: 90,
                speedMph: 10,
                heightFt: double.nan,
              ),
            ]),
            throwsArgumentError,
          );
          expect(
            () => builder.windProfile(const [
              WindPoint(
                rangeFt: 0,
                originDeg: 90,
                speedMph: 10,
                heightFt: double.infinity,
              ),
            ]),
            throwsArgumentError,
          );
          expect(
            () => builder.windProfile(const [
              WindPoint(
                rangeFt: 0,
                originDeg: 90,
                speedMph: 10,
                heightFt: double.negativeInfinity,
              ),
            ]),
            throwsArgumentError,
          );

          expect(
            builder.windProfile(const [
              WindPoint(
                rangeFt: 0,
                originDeg: 90,
                speedMph: 10,
                heightFt: null,
              ),
              WindPoint(
                rangeFt: 300,
                originDeg: 90,
                speedMph: 10,
                heightFt: 10,
              ),
            ]),
            same(builder),
          );
        } finally {
          builder.dispose();
        }
      },
    );
  });

  group('Context solve validation', () {
    test('all 8 solve methods validate range ordering, sign, and bounds', () {
      final builder = Builder()
        ..ballisticCoefficientPsi(0.243)
        ..bcDragFunction(DragFunction.g7)
        ..diameterInch(0.308)
        ..massGrains(168)
        ..initialVelocityFps(2700)
        ..zeroDistanceYds(100);
      final context = builder.build();
      try {
        final ftMethods = <String, List<Object> Function(Iterable<int>)>{
          'solveFt': context.solveFt,
          'solveElrFt': context.solveElrFt,
          'solveInverseFt': context.solveInverseFt,
          'solveInverseElrFt': context.solveInverseElrFt,
        };
        for (final entry in ftMethods.entries) {
          final fn = entry.value;
          expect(() => fn(const [-1]), throwsRangeError, reason: entry.key);
          expect(
            () => fn(const [0x100000000]),
            throwsRangeError,
            reason: entry.key,
          );
          expect(
            () => fn(const [100, 100]),
            throwsArgumentError,
            reason: entry.key,
          );
          expect(
            () => fn(const [200, 100]),
            throwsArgumentError,
            reason: entry.key,
          );
        }

        final ydsMethods = <String, List<Object> Function(Iterable<num>)>{
          'solveYds': context.solveYds,
          'solveElrYds': context.solveElrYds,
          'solveInverseYds': context.solveInverseYds,
          'solveInverseElrYds': context.solveInverseElrYds,
        };
        for (final entry in ydsMethods.entries) {
          final fn = entry.value;
          expect(
            () => fn(const [-0.1]),
            throwsArgumentError,
            reason: entry.key,
          );
          expect(
            () => fn(const [double.nan]),
            throwsArgumentError,
            reason: entry.key,
          );
          expect(
            () => fn(const [double.infinity]),
            throwsArgumentError,
            reason: entry.key,
          );
          expect(() => fn(const [1e100]), throwsRangeError, reason: entry.key);
          expect(
            () => fn(const [0xFFFFFFFF / 3 + 1]),
            throwsRangeError,
            reason: entry.key,
          );
          expect(
            () => fn(const [100, 100]),
            throwsArgumentError,
            reason: entry.key,
          );
          expect(
            () => fn(const [100.0, 100.1]),
            throwsArgumentError,
            reason: entry.key,
          );
          expect(
            () => fn(const [200, 100]),
            throwsArgumentError,
            reason: entry.key,
          );
        }
      } finally {
        context.dispose();
        builder.dispose();
      }
    });
  });

  group('Conversion validation', () {
    test('all 43 conversion functions reject non-finite doubles', () {
      final unary = <String, double Function(double)>{
        'moaToMil': moaToMil,
        'moaToDeg': moaToDeg,
        'moaToIphy': moaToIphy,
        'milToMoa': milToMoa,
        'milToDeg': milToDeg,
        'milToIphy': milToIphy,
        'degToMoa': degToMoa,
        'degToMil': degToMil,
        'jToFtLbs': jToFtLbs,
        'ftLbsToJ': ftLbsToJ,
        'mToYd': mToYd,
        'ydToFt': ydToFt,
        'mToFt': mToFt,
        'ftToIn': ftToIn,
        'mmToIn': mmToIn,
        'cmToIn': cmToIn,
        'ydToM': ydToM,
        'ftToM': ftToM,
        'ftToYd': ftToYd,
        'inToMm': inToMm,
        'inToCm': inToCm,
        'inToFt': inToFt,
        'paToInHg': paToInHg,
        'mbarToInHg': mbarToInHg,
        'psiToInHg': psiToInHg,
        'lbsToGrain': lbsToGrain,
        'gToGrain': gToGrain,
        'kgToGrain': kgToGrain,
        'kgSqMToPmsi': kgSqMToPmsi,
        'fpsToMps': fpsToMps,
        'mpsToFps': mpsToFps,
        'kphToMph': kphToMph,
        'knToMph': knToMph,
        'msToS': msToS,
        'usToS': usToS,
        'sToMs': sToMs,
        'sToUs': sToUs,
        'degCToDegF': degCToDegF,
      };
      expect(unary, hasLength(38));

      final binary = <String, double Function(double, double)>{
        'moaToInch': moaToInch,
        'milToInch': milToInch,
        'inchToMoa': inchToMoa,
        'inchToMil': inchToMil,
        'inchToDeg': inchToDeg,
      };
      expect(binary, hasLength(5));

      const nonFinite = [double.nan, double.infinity, double.negativeInfinity];
      for (final entry in unary.entries) {
        for (final bad in nonFinite) {
          expect(
            () => entry.value(bad),
            throwsArgumentError,
            reason: '${entry.key}($bad)',
          );
        }
      }
      for (final entry in binary.entries) {
        for (final bad in nonFinite) {
          expect(
            () => entry.value(bad, 300.0),
            throwsArgumentError,
            reason: '${entry.key}($bad, 300.0)',
          );
          expect(
            () => entry.value(1.0, bad),
            throwsArgumentError,
            reason: '${entry.key}(1.0, $bad)',
          );
        }
      }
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
