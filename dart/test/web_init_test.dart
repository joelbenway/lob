// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

@TestOn('browser')
library;

import 'package:lob/lob.dart';
import 'package:test/test.dart';

void main() {
  // Ordered intentionally so premature-use checks execute before the
  // singleton WebAssembly runtime is initialized.
  test('premature API use before initializeLob throws StateError', () {
    final mentionsInitialize = isA<StateError>().having(
      (e) => e.message,
      'message',
      contains('initializeLob()'),
    );

    expect(version, throwsA(mentionsInitialize));
    expect(Builder.new, throwsA(mentionsInitialize));
    expect(() => moaToMil(1.0), throwsA(mentionsInitialize));
  });

  test('concurrent initializeLob calls share one init and succeed', () async {
    await Future.wait<void>([
      initializeLob(),
      initializeLob(),
      initializeLob(),
    ]);

    expect(version(), matches(RegExp(r'^\d+\.\d+\.\d+$')));

    // Subsequent call after completion is idempotent.
    await initializeLob();
  });

  test('repeated builds and large solves survive WASM memory growth', () {
    // Hold enough retained builder drag-table buffers (~20 MB) to push
    // Emscripten linear memory past its 16 MB initial size and force
    // WebAssembly.Memory.grow() (detaching prior ArrayBuffers).
    const tableLen = 100000;
    final bigMachs = List<double>.generate(
      tableLen,
      (i) => 0.1 + i * 0.00005,
      growable: false,
    );
    final bigDrags = List<double>.filled(tableLen, 0.25, growable: false);

    final pressureBuilders = <Builder>[];
    final validMachs = const <double>[0.0, 0.5, 1.0, 1.5, 2.0, 3.0, 5.0];
    final validDrags = const <double>[0.14, 0.14, 0.38, 0.36, 0.32, 0.27, 0.22];
    final windPoints = const <WindPoint>[
      WindPoint(rangeFt: 0, headingDeg: 90, speedMph: 8, heightFt: 10),
      WindPoint(rangeFt: 1500, headingDeg: 110, speedMph: 12, heightFt: 15),
      WindPoint(rangeFt: 3000, headingDeg: 75, speedMph: 10),
    ];
    final rangesFt = List<int>.generate(5000, (i) => i, growable: false);

    final preGrowthBuilder = Builder()
      ..machVsDragTable(validMachs, validDrags)
      ..diameterInch(0.308)
      ..massGrains(168)
      ..initialVelocityFps(2700)
      ..zeroDistanceYds(100)
      ..windProfile(windPoints)
      ..windShearExponent(0.143);
    final preGrowthCtx = preGrowthBuilder.build();

    try {
      for (var i = 0; i < 26; i++) {
        final b = Builder()..machVsDragTable(bigMachs, bigDrags);
        pressureBuilders.add(b);
      }

      // Context created before memory growth must still solve cleanly after
      // the prior ArrayBuffer has been detached.
      final preRows = preGrowthCtx.solveFt(rangesFt);
      expect(preRows.length, greaterThan(1000));
      expect(preRows.first.rangeFt, equals(0));
      expect(preRows.first.velocityFps, equals(2700));
      expect(preRows.last.elevationInch.isFinite, isTrue);

      // Build and solve across newly grown linear memory with custom drag
      // tables, wind profiles, and 5,000-range forward & inverse solves.
      for (var iter = 0; iter < 3; iter++) {
        final builder = Builder()
          ..machVsDragTable(validMachs, validDrags)
          ..diameterInch(0.308)
          ..massGrains(168)
          ..initialVelocityFps(2700)
          ..zeroDistanceYds(100)
          ..windProfile(windPoints)
          ..windShearExponent(0.143);

        // Replace retained buffers to exercise allocate-before-free across
        // grown memory as well.
        builder.windProfile(windPoints);

        final ctx = builder.build();
        try {
          final rows = ctx.solveFt(rangesFt);
          expect(rows.length, greaterThan(1000));
          expect(rows.first.rangeFt, equals(0));
          expect(rows.first.velocityFps, equals(2700));
          for (final row in rows) {
            expect(row.rangeYds.isFinite, isTrue);
            expect(row.elevationInch.isFinite, isTrue);
            expect(row.deflectionInch.isFinite, isTrue);
            expect(row.timeOfFlightSec.isFinite, isTrue);
          }

          final inv = ctx.solveInverseYds(const [100, 300, 600]);
          expect(inv, hasLength(3));
          for (final row in inv) {
            expect(row.elevationMoa.isFinite, isTrue);
            expect(row.deflectionMoa.isFinite, isTrue);
            expect(row.timeOfFlightSec.isFinite, isTrue);
          }
        } finally {
          ctx.dispose();
          builder.dispose();
        }
      }
    } finally {
      preGrowthCtx.dispose();
      preGrowthBuilder.dispose();
      for (final b in pressureBuilders) {
        b.dispose();
      }
    }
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
