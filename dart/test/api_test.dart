// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

import 'dart:typed_data';

import 'package:lob/lob.dart';
import 'package:test/test.dart';

Builder _make308Builder() => Builder()
  ..ballisticCoefficientPsi(0.243)
  ..bcDragFunction(DragFunction.g7)
  ..diameterInch(0.308)
  ..massGrains(168)
  ..initialVelocityFps(2700)
  ..zeroDistanceYds(100);

void main() {
  setUpAll(() async {
    await initializeLob();
    await initializeLob();
  });

  group('version and lifecycle', () {
    test('version returns a SemVer string', () {
      expect(version(), matches(RegExp(r'^\d+\.\d+\.\d+$')));
    });

    test('all 41 Builder setters and reset are fluent and chainable', () {
      final builder = Builder();
      try {
        expect(builder.ballisticCoefficientPsi(0.243), same(builder));
        expect(builder.bcAtmosphere(Atmosphere.icao), same(builder));
        expect(builder.bcDragFunction(DragFunction.g7), same(builder));
        expect(builder.diameterInch(0.308), same(builder));
        expect(builder.meplatDiameterInch(0.06), same(builder));
        expect(builder.baseDiameterInch(0.26), same(builder));
        expect(builder.lengthInch(1.2), same(builder));
        expect(builder.noseLengthInch(0.6), same(builder));
        expect(builder.tailLengthInch(0.2), same(builder));
        expect(builder.ogiveRtR(0.8), same(builder));
        expect(
          builder.machVsDragTable(const [0.5, 2.5], const [0.2, 0.3]),
          same(builder),
        );
        expect(
          builder.bcVelocityBands(const [2000, 3000], const [0.24, 0.25]),
          same(builder),
        );
        expect(
          builder.splineCoefficients(List<double>.filled(60, 0.1)),
          same(builder),
        );
        expect(builder.massGrains(168), same(builder));
        expect(builder.initialVelocityFps(2700), same(builder));
        expect(builder.opticHeightInches(1.5), same(builder));
        expect(builder.opticLateralOffsetInches(0.0), same(builder));
        expect(builder.twistInchesPerTurn(10.0), same(builder));
        expect(builder.zeroAngleMoa(3.0), same(builder));
        expect(builder.zeroAzimuthMoa(0.0), same(builder));
        expect(builder.zeroDistanceYds(100.0), same(builder));
        expect(builder.zeroImpactHeightInches(0.0), same(builder));
        expect(builder.altitudeOfFiringSiteFt(0.0), same(builder));
        expect(builder.airPressureInHg(29.92), same(builder));
        expect(builder.altitudeOfBarometerFt(0.0), same(builder));
        expect(builder.temperatureDegF(59.0), same(builder));
        expect(builder.altitudeOfThermometerFt(0.0), same(builder));
        expect(builder.relativeHumidityPercent(50.0), same(builder));
        expect(builder.windHeadingClock(ClockAngle.iii), same(builder));
        expect(builder.windHeadingDeg(90.0), same(builder));
        expect(builder.windSpeedFps(10.0), same(builder));
        expect(builder.windSpeedMph(10.0), same(builder));
        expect(
          builder.windProfile(const [
            WindPoint(rangeFt: 0, originDeg: 90, speedMph: 10),
          ]),
          same(builder),
        );
        expect(builder.windShearExponent(0.143), same(builder));
        expect(builder.azimuthDeg(90.0), same(builder));
        expect(builder.latitudeDeg(45.0), same(builder));
        expect(builder.rangeAngleDeg(0.0), same(builder));
        expect(builder.minimumSpeed(500), same(builder));
        expect(builder.minimumEnergy(100), same(builder));
        expect(builder.maximumTime(5.0), same(builder));
        expect(builder.stepSize(36), same(builder));
        expect(builder.reset(), same(builder));
      } finally {
        builder.dispose();
      }
    });

    test(
      'repeated build returns independent Contexts and dispose is idempotent',
      () {
        final builder = _make308Builder();
        final ctx1 = builder.build();
        final ctx2 = builder.build();

        try {
          expect(
            ctx1.solveYds(const [100]),
            equals(ctx2.solveYds(const [100])),
          );

          ctx1.dispose();
          ctx1.dispose();

          expect(() => ctx1.solveFt(const []), throwsStateError);
          expect(() => ctx1.solveYds(const [100]), throwsStateError);
          expect(() => ctx1.solveElrFt(const []), throwsStateError);
          expect(() => ctx1.solveElrYds(const [100]), throwsStateError);
          expect(() => ctx1.solveInverseFt(const []), throwsStateError);
          expect(() => ctx1.solveInverseYds(const [100]), throwsStateError);
          expect(() => ctx1.solveInverseElrFt(const []), throwsStateError);
          expect(() => ctx1.solveInverseElrYds(const [100]), throwsStateError);

          // Disposing ctx1 must not affect ctx2.
          expect(ctx2.solveYds(const [100, 200]), hasLength(2));
        } finally {
          ctx2.dispose();
          ctx2.dispose();
        }

        // Reset clears configuration and requires reconfiguration before build.
        builder.reset();
        expect(builder.build, throwsA(isA<LobError>()));

        builder.dispose();
        builder.dispose();

        expect(() => builder.ballisticCoefficientPsi(0.243), throwsStateError);
        expect(builder.reset, throwsStateError);
        expect(builder.build, throwsStateError);
      },
    );

    test(
      'invalid builder configuration throws LobError with matching code',
      () {
        final builder = Builder();
        try {
          expect(
            builder.build,
            throwsA(
              isA<LobError>()
                  .having((e) => e.code, 'code', isNonZero)
                  .having((e) => e.errorCode, 'errorCode', isNotNull)
                  .having(
                    (e) => e.errorCode?.code,
                    'errorCode.code',
                    isNonZero,
                  ),
            ),
          );
        } finally {
          builder.dispose();
        }
      },
    );
  });

  group('solvers', () {
    test('canonical .308 G7 forward solve matches feet and yards', () {
      final builder = _make308Builder();
      final context = builder.build();
      try {
        final yards = context.solveYds(const [0, 100, 200, 300]);
        final feet = context.solveFt(const [0, 300, 600, 900]);

        expect(yards, hasLength(4));
        expect(yards.map((r) => r.rangeYds).toList(), [
          0.0,
          100.0,
          200.0,
          300.0,
        ]);
        expect(feet, equals(yards));

        for (final row in yards) {
          expect(row.velocityFps, greaterThan(0));
          expect(row.mach, greaterThan(0));
          expect(row.mach.isFinite, isTrue);
          expect(row.energyFtLbs, greaterThan(0));
          expect(row.elevationInch.isFinite, isTrue);
          expect(row.deflectionInch.isFinite, isTrue);
          expect(row.timeOfFlightSec.isFinite, isTrue);
        }
        for (var i = 1; i < yards.length; i++) {
          expect(yards[i].velocityFps, lessThan(yards[i - 1].velocityFps));
        }
      } finally {
        context.dispose();
        builder.dispose();
      }
    });

    test('inverse and ELR solves work and ELR diverges at long range', () {
      final builder = _make308Builder();
      final context = builder.build();
      try {
        final invYds = context.solveInverseYds(const [0, 100, 200, 300]);
        final invFt = context.solveInverseFt(const [0, 300, 600, 900]);
        expect(invYds, hasLength(4));
        expect(invFt, equals(invYds));
        expect(invYds[0].rangeFt, equals(0));
        expect(invYds[0].elevationMoa, equals(0.0));
        expect(invYds[0].deflectionMoa, equals(0.0));
        expect(invYds[0].mach, greaterThan(0));

        final elrYds = context.solveElrYds(const [0, 100, 200, 300]);
        final elrFt = context.solveElrFt(const [0, 300, 600, 900]);
        expect(elrYds, hasLength(4));
        expect(elrFt, equals(elrYds));

        final invElrYds = context.solveInverseElrYds(const [0, 100, 200, 300]);
        final invElrFt = context.solveInverseElrFt(const [0, 300, 600, 900]);
        expect(invElrYds, hasLength(4));
        expect(invElrFt, equals(invElrYds));
        expect(invElrYds[0].rangeFt, equals(0));
        expect(invElrYds[0].elevationMoa, equals(0.0));
        expect(invElrYds[0].deflectionMoa, equals(0.0));

        // ELR lapse-scaled air diverges measurably from standard at long range.
        final stdLong = context.solveYds(const [1000, 1500]);
        final elrLong = context.solveElrYds(const [1000, 1500]);
        expect(stdLong, hasLength(2));
        expect(elrLong, hasLength(2));
        expect(
          (elrLong[1].elevationInch - stdLong[1].elevationInch).abs(),
          greaterThan(0.1),
        );

        // Unreachable ELR inverse range stops before unreachable target.
        final unreachable = context.solveInverseElrFt(const [300, 50000]);
        expect(unreachable, hasLength(1));
        expect(unreachable[0].elevationMoa.isFinite, isTrue);
        expect(context.solveInverseElrFt(const [50000]), isEmpty);
      } finally {
        context.dispose();
        builder.dispose();
      }
    });

    test('fall-short trajectory returns fewer rows without throwing', () {
      final builder = _make308Builder()..minimumSpeed(2400);
      final context = builder.build();
      try {
        final rows = context.solveYds(const [0, 100, 500, 1000, 2000, 3000]);
        expect(rows, isNotEmpty);
        expect(rows.length, lessThan(6));

        final clamped = context.solveFt(const [50000]);
        expect(clamped, hasLength(1));
        expect(clamped[0].rangeFt, lessThan(50000));
      } finally {
        context.dispose();
        builder.dispose();
      }
    });

    test(
      'fractional initialVelocityFps and arrival mach work across solvers',
      () {
        (List<ForwardRow>, List<InverseRow>) solveMv(double mv) {
          final builder = _make308Builder()..initialVelocityFps(mv);
          final ctx = builder.build();
          try {
            return (
              ctx.solveYds(const [0, 500]),
              ctx.solveInverseYds(const [0, 500]),
            );
          } finally {
            ctx.dispose();
            builder.dispose();
          }
        }

        final (fwdA, _) = solveMv(2700.0);
        final (fwdB, invB) = solveMv(2700.5);
        expect(fwdB[0].velocityFps, equals(2700.5));
        expect(fwdB[1].velocityFps, greaterThan(fwdA[1].velocityFps));
        expect(fwdB[1].elevationInch, greaterThan(fwdA[1].elevationInch));
        expect(fwdB[1].mach, greaterThan(fwdA[1].mach));
        expect(invB[1].velocityFps, closeTo(fwdB[1].velocityFps, 1e-12));
        expect(invB[1].mach, closeTo(fwdB[1].mach, 1e-12));
      },
    );

    test('empty range list returns empty List on all 8 solve methods', () {
      final builder = _make308Builder();
      final context = builder.build();
      try {
        expect(context.solveFt(const []), isEmpty);
        expect(context.solveYds(const []), isEmpty);
        expect(context.solveElrFt(const []), isEmpty);
        expect(context.solveElrYds(const []), isEmpty);
        expect(context.solveInverseFt(const []), isEmpty);
        expect(context.solveInverseYds(const []), isEmpty);
        expect(context.solveInverseElrFt(const []), isEmpty);
        expect(context.solveInverseElrYds(const []), isEmpty);
      } finally {
        context.dispose();
        builder.dispose();
      }
    });

    test('large range list succeeds cleanly', () {
      final builder = _make308Builder();
      final context = builder.build();
      try {
        final yards = List<int>.generate(1000, (i) => i);
        final rows = context.solveYds(yards);
        expect(rows, hasLength(1000));
        expect(rows.first.rangeFt, equals(0));
        expect(rows.last.rangeFt, equals(999 * 3));
      } finally {
        context.dispose();
        builder.dispose();
      }
    });
  });

  group('drag modes, wind profiles, offsets, and Coriolis', () {
    test('bcVelocityBands, machVsDragTable, and splineCoefficients work', () {
      final builder = _make308Builder()
        ..bcVelocityBands(const [2000, 3000], const [0.24, 0.24]);
      final ctxBands1 = builder.build();
      final row1 = ctxBands1.solveYds(const [300]).single;
      ctxBands1.dispose();

      builder.bcVelocityBands(const [2000, 3000], const [0.26, 0.26]);
      final ctxBands2 = builder.build();
      final row2 = ctxBands2.solveYds(const [300]).single;
      ctxBands2.dispose();
      expect(row1.elevationInch, isNot(equals(row2.elevationInch)));

      builder.machVsDragTable(
        const [0.0, 0.5, 1.0, 1.5, 2.0, 3.0, 5.0],
        const [0.14, 0.14, 0.38, 0.36, 0.32, 0.27, 0.22],
      );
      final ctxTable = builder.build();
      expect(ctxTable.solveYds(const [100, 300]), hasLength(2));
      ctxTable.dispose();

      final coefs = List<double>.filled(60, 0.0);
      for (var seg = 0; seg < 15; seg++) {
        coefs[seg * 4] = 0.25;
      }
      builder.splineCoefficients(coefs);
      final ctxSpline = builder.build();
      expect(ctxSpline.solveYds(const [100, 300]), hasLength(2));
      ctxSpline.dispose();

      builder.dispose();
    });

    test(
      'windProfile with null vs explicit heightFt and windShearExponent',
      () {
        final bNull = _make308Builder()
          ..windShearExponent(0.2)
          ..windProfile(const [
            WindPoint(rangeFt: 0, originDeg: 90, speedMph: 10),
            WindPoint(rangeFt: 1000, originDeg: 90, speedMph: 10, heightFt: 10),
          ]);
        final cNull = bNull.build();
        final rowsNull = cNull.solveYds(const [100, 200, 300]);
        cNull.dispose();
        bNull.dispose();

        final bOneFt = _make308Builder()
          ..windShearExponent(0.2)
          ..windProfile(const [
            WindPoint(rangeFt: 0, originDeg: 90, speedMph: 10, heightFt: 1.0),
            WindPoint(rangeFt: 1000, originDeg: 90, speedMph: 10, heightFt: 10),
          ]);
        final cOneFt = bOneFt.build();
        final rowsOneFt = cOneFt.solveYds(const [100, 200, 300]);
        cOneFt.dispose();
        bOneFt.dispose();

        expect(rowsNull, equals(rowsOneFt));
        expect(rowsNull.last.deflectionInch, isNot(equals(0.0)));
      },
    );

    test(
      'windProfile(const []) after populated profile fails build with LobError',
      () {
        final builder = _make308Builder()
          ..windProfile(const [
            WindPoint(rangeFt: 0, originDeg: 90, speedMph: 10),
          ]);
        final validCtx = builder.build();
        expect(validCtx.solveYds(const [100]), hasLength(1));
        validCtx.dispose();

        builder.windProfile(const []);
        try {
          expect(
            builder.build,
            throwsA(
              isA<LobError>().having(
                (e) => e.errorCode,
                'errorCode',
                equals(LobErrorCode.windProfileInvalid),
              ),
            ),
          );
        } finally {
          builder.dispose();
        }
      },
    );

    test('opticLateralOffsetInches, zeroAzimuthMoa, and Coriolis setters', () {
      final offsetBuilder = Builder()
        ..initialVelocityFps(2750)
        ..ballisticCoefficientPsi(0.372)
        ..zeroDistanceYds(100)
        ..opticHeightInches(1.5)
        ..opticLateralOffsetInches(1.5);
      final offsetCtx = offsetBuilder.build();
      final row0 = offsetCtx.solveYds(const [0]).single;
      expect(row0.elevationInch, equals(-1.5));
      expect(row0.deflectionInch, equals(-1.5));
      offsetCtx.dispose();
      offsetBuilder.dispose();

      final azBuilder = _make308Builder()..zeroAzimuthMoa(2.0);
      final azCtx = azBuilder.build();
      final azRow = azCtx.solveYds(const [300]).single;
      expect(azRow.deflectionInch.abs(), greaterThan(1.0));
      azCtx.dispose();
      azBuilder.dispose();

      final baseBuilder = _make308Builder();
      final baseCtx = baseBuilder.build();
      final baseDefl = baseCtx.solveYds(const [1000]).single.deflectionInch;
      baseCtx.dispose();
      baseBuilder.dispose();

      final coriolisBuilder = _make308Builder()
        ..latitudeDeg(45.0)
        ..azimuthDeg(90.0);
      final coriolisCtx = coriolisBuilder.build();
      final coriolisRow = coriolisCtx.solveYds(const [1000]).single;
      expect(coriolisRow.deflectionInch, isNot(equals(baseDefl)));
      coriolisCtx.dispose();
      coriolisBuilder.dispose();
    });

    test(
      'failed machVsDragTable or windProfile replacement preserves prior buffers',
      () {
        final builder = _make308Builder()
          ..machVsDragTable(
            const [0.0, 0.5, 1.0, 1.5, 2.0, 3.0, 5.0],
            const [0.14, 0.14, 0.38, 0.36, 0.32, 0.27, 0.22],
          )
          ..windProfile(const [
            WindPoint(rangeFt: 0, originDeg: 90, speedMph: 10, heightFt: 5.0),
            WindPoint(
              rangeFt: 900,
              originDeg: 90,
              speedMph: 12,
              heightFt: 10.0,
            ),
          ]);

        final baselineCtx = builder.build();
        final baseline = baselineCtx.solveYds(const [100, 300]);
        baselineCtx.dispose();

        expect(
          () => builder.machVsDragTable(const [1.0], const [0.2, 0.3]),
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

        final afterFailCtx = builder.build();
        final afterFail = afterFailCtx.solveYds(const [100, 300]);
        afterFailCtx.dispose();
        builder.dispose();

        expect(afterFail, equals(baseline));
      },
    );
  });

  group('unit conversions', () {
    test('all 43 conversion functions return finite expected values', () {
      expect(moaToMil(1.0).isFinite, isTrue);
      expect(moaToDeg(60.0), closeTo(1.0, 1e-9));
      expect(moaToIphy(1.0), closeTo(1.047, 1e-9));
      expect(moaToInch(1.0, 300.0), closeTo(1.047, 1e-9));
      expect(milToMoa(1.0).isFinite, isTrue);
      expect(milToDeg(1.0).isFinite, isTrue);
      expect(milToIphy(1.0).isFinite, isTrue);
      expect(milToInch(1.0, 300.0).isFinite, isTrue);
      expect(degToMoa(1.0), closeTo(60.0, 1e-9));
      expect(degToMil(1.0).isFinite, isTrue);
      expect(inchToMoa(1.047, 300.0), closeTo(1.0, 1e-9));
      expect(inchToMil(3.6, 300.0), closeTo(1.0, 1e-3));
      expect(inchToDeg(1.0, 300.0).isFinite, isTrue);
      expect(jToFtLbs(1.0).isFinite, isTrue);
      expect(ftLbsToJ(1.0).isFinite, isTrue);
      expect(mToYd(1.0).isFinite, isTrue);
      expect(ydToFt(100.0), closeTo(300.0, 1e-9));
      expect(mToFt(1.0).isFinite, isTrue);
      expect(ftToIn(1.0), closeTo(12.0, 1e-9));
      expect(mmToIn(25.4), closeTo(1.0, 1e-6));
      expect(cmToIn(2.54), closeTo(1.0, 1e-6));
      expect(ydToM(1.0).isFinite, isTrue);
      expect(ftToM(1.0).isFinite, isTrue);
      expect(ftToYd(300.0), closeTo(100.0, 1e-9));
      expect(inToMm(1.0), closeTo(25.4, 1e-6));
      expect(inToCm(1.0), closeTo(2.54, 1e-6));
      expect(inToFt(12.0), closeTo(1.0, 1e-9));
      expect(paToInHg(101325.0), closeTo(29.92125, 1e-3));
      expect(mbarToInHg(1013.25), closeTo(29.92125, 1e-3));
      expect(psiToInHg(14.696), closeTo(29.92125, 1e-3));
      expect(lbsToGrain(1.0), closeTo(7000.0, 1e-6));
      expect(gToGrain(1.0).isFinite, isTrue);
      expect(kgToGrain(1.0).isFinite, isTrue);
      expect(kgSqMToPmsi(1.0).isFinite, isTrue);
      expect(fpsToMps(1.0).isFinite, isTrue);
      expect(mpsToFps(1.0).isFinite, isTrue);
      expect(kphToMph(1.0).isFinite, isTrue);
      expect(knToMph(1.0).isFinite, isTrue);
      expect(msToS(1000.0), closeTo(1.0, 1e-9));
      expect(usToS(1000000.0), closeTo(1.0, 1e-9));
      expect(sToMs(1.0), closeTo(1000.0, 1e-9));
      expect(sToUs(1.0), closeTo(1000000.0, 1e-9));
      expect(degCToDegF(0.0), closeTo(32.0, 1e-9));
      expect(degCToDegF(100.0), closeTo(212.0, 1e-9));
    });

    test('conversion inverse pairs round-trip within 1e-9', () {
      expect(milToMoa(moaToMil(3.5)), closeTo(3.5, 1e-9));
      expect(degToMoa(moaToDeg(15.0)), closeTo(15.0, 1e-9));
      expect(degToMil(milToDeg(4.2)), closeTo(4.2, 1e-9));
      expect(inchToMoa(moaToInch(2.5, 300.0), 300.0), closeTo(2.5, 1e-9));
      expect(inchToMil(milToInch(1.75, 300.0), 300.0), closeTo(1.75, 1e-9));
      expect(ftToYd(ydToFt(250.0)), closeTo(250.0, 1e-9));
      expect(inToFt(ftToIn(7.5)), closeTo(7.5, 1e-9));
      expect(inToMm(mmToIn(127.0)), closeTo(127.0, 1e-9));
      expect(inToCm(cmToIn(12.7)), closeTo(12.7, 1e-9));
      expect(mToYd(ydToM(500.0)), closeTo(500.0, 1e-9));
      expect(mToFt(ftToM(1500.0)), closeTo(1500.0, 1e-9));
      expect(mpsToFps(fpsToMps(2700.0)), closeTo(2700.0, 1e-9));
      expect(ftLbsToJ(jToFtLbs(3500.0)), closeTo(3500.0, 1e-9));
      expect(sToMs(msToS(250.0)), closeTo(250.0, 1e-9));
      expect(sToUs(usToS(12500.0)), closeTo(12500.0, 1e-9));
    });
  });

  group('Context derived accessors', () {
    test('exposes exact values, owned spline copy, and guards disposed', () {
      final b = _make308Builder()
        ..lengthInch(1.38)
        ..twistInchesPerTurn(8.0)
        ..windHeadingClock(ClockAngle.iii)
        ..windSpeedMph(10.0)
        ..altitudeOfFiringSiteFt(5000.0)
        ..temperatureDegF(20.0)
        ..relativeHumidityPercent(80.0);
      final ctx = b.build();
      b.dispose();

      final sos = ctx.speedOfSoundFps;
      expect(sos.isFinite, isTrue);
      expect(sos, isNot(equals(1116.45)));
      expect(ctx.airDensityLbsPerCuFt, greaterThan(0.0));
      expect(ctx.gravityFpsSq.isFinite, isTrue);
      final za = ctx.zeroAngleMoa;
      final zaz = ctx.zeroAzimuthMoa;
      expect(za.isFinite, isTrue);
      expect(zaz.isFinite, isTrue);
      expect(ctx.stabilityFactor.isFinite, isTrue);
      expect(ctx.aerodynamicJumpMoa.isFinite, isTrue);
      final coefs = ctx.splineCoefficients();
      expect(coefs, isA<Float32List>());
      expect(coefs.length, equals(60));
      final saved = Float32List.fromList(coefs);
      final expected = ctx.solveYds([0, 300, 600]);
      expect(expected[2].mach, equals(expected[2].velocityFps / sos));
      ctx.dispose();

      expect(coefs, equals(saved));
      expect(() => ctx.speedOfSoundFps, throwsStateError);
      expect(() => ctx.airDensityLbsPerCuFt, throwsStateError);
      expect(() => ctx.gravityFpsSq, throwsStateError);
      expect(() => ctx.zeroAngleMoa, throwsStateError);
      expect(() => ctx.zeroAzimuthMoa, throwsStateError);
      expect(() => ctx.stabilityFactor, throwsStateError);
      expect(() => ctx.aerodynamicJumpMoa, throwsStateError);
      expect(ctx.splineCoefficients, throwsStateError);

      final rebuilt = Builder()
        ..splineCoefficients(coefs)
        ..diameterInch(0.308)
        ..massGrains(168)
        ..lengthInch(1.38)
        ..twistInchesPerTurn(8.0)
        ..initialVelocityFps(2700)
        ..zeroAngleMoa(za)
        ..zeroAzimuthMoa(zaz)
        ..windHeadingClock(ClockAngle.iii)
        ..windSpeedMph(10.0)
        ..altitudeOfFiringSiteFt(5000.0)
        ..temperatureDegF(20.0)
        ..relativeHumidityPercent(80.0);
      final ctx2 = rebuilt.build();
      rebuilt.dispose();
      final got = ctx2.solveYds([0, 300, 600]);
      ctx2.dispose();
      expect(got[2].velocityFps, equals(expected[2].velocityFps));
      expect(got[2].timeOfFlightSec, equals(expected[2].timeOfFlightSec));

      final plain = Builder()
        ..ballisticCoefficientPsi(0.243)
        ..initialVelocityFps(2700)
        ..zeroAngleMoa(5.0);
      final ctxPlain = plain.build();
      plain.dispose();
      expect(ctxPlain.stabilityFactor.isNaN, isTrue);
      expect(ctxPlain.aerodynamicJumpMoa, equals(0.0));
      ctxPlain.dispose();
    });
  });

  group('Wind origin API', () {
    test('clock, degree, and profile origin match opposite heading', () {
      final b1 = _make308Builder()
        ..windOriginClock(ClockAngle.xii)
        ..windSpeedMph(10.0);
      final b2 = _make308Builder()
        ..windHeadingClock(ClockAngle.vi)
        ..windSpeedMph(10.0);
      final c1 = b1.build();
      final c2 = b2.build();
      b1.dispose();
      b2.dispose();
      expect(c1.solveYds([300]), equals(c2.solveYds([300])));
      c1.dispose();
      c2.dispose();

      final d1 = _make308Builder()
        ..windOriginDeg(90.0)
        ..windSpeedMph(10.0);
      final d2 = _make308Builder()
        ..windHeadingDeg(270.0)
        ..windSpeedMph(10.0);
      final cd1 = d1.build();
      final cd2 = d2.build();
      d1.dispose();
      d2.dispose();
      expect(cd1.solveYds([300]), equals(cd2.solveYds([300])));
      cd1.dispose();
      cd2.dispose();

      final p1 = _make308Builder()
        ..windProfile([
          const WindPoint(rangeFt: 0.0, originDeg: 90.0, speedMph: 10.0),
        ]);
      final p2 = _make308Builder()
        ..windOriginDeg(90.0)
        ..windSpeedMph(10.0);
      final cp1 = p1.build();
      final cp2 = p2.build();
      p1.dispose();
      p2.dispose();
      expect(cp1.solveYds([0, 300]), equals(cp2.solveYds([0, 300])));
      expect(cp1.solveYds([300])[0].deflectionInch, lessThan(0.0));
      cp1.dispose();
      cp2.dispose();

      for (final badDeg in const [360.1, -360.1, 450.0]) {
        final bo = _make308Builder()
          ..windOriginDeg(badDeg)
          ..windSpeedMph(10.0);
        final bh = _make308Builder()
          ..windHeadingDeg(badDeg)
          ..windSpeedMph(10.0);
        try {
          expect(
            bo.build,
            throwsA(
              isA<LobError>().having(
                (e) => e.errorCode,
                'errorCode',
                equals(LobErrorCode.windHeadingOor),
              ),
            ),
          );
          expect(
            bh.build,
            throwsA(
              isA<LobError>().having(
                (e) => e.errorCode,
                'errorCode',
                equals(LobErrorCode.windHeadingOor),
              ),
            ),
          );
        } finally {
          bo.dispose();
          bh.dispose();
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
