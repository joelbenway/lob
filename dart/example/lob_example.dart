// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

import 'package:lob/lob.dart';

Future<void> main() async {
  // Required once before calling any lob API on Web; synchronous no-op after
  // the ABI check on native platforms.
  await initializeLob();

  final builder = Builder();
  Context? ctx;
  try {
    builder
      ..ballisticCoefficientPsi(0.243)
      ..bcDragFunction(DragFunction.g7)
      ..diameterInch(0.308)
      ..massGrains(168)
      ..initialVelocityFps(2700)
      ..zeroDistanceYds(100.0);

    ctx = builder.build();

    // Forward trajectory in yards (drop and deflection in inches).
    for (final row in ctx.solveYds([0, 100, 200, 300])) {
      print(
        '${row.rangeYds.toStringAsFixed(0)} yd: '
        'drop ${row.elevationInch.toStringAsFixed(2)} in, '
        'vel ${row.velocityFps} fps',
      );
    }

    // Inverse sight adjustments in yards (elevation and windage in MOA).
    for (final row in ctx.solveInverseYds([100, 200, 300])) {
      print(
        '${row.rangeYds.toStringAsFixed(0)} yd: '
        'dial ${row.elevationMoa.toStringAsFixed(2)} MOA up',
      );
    }
  } finally {
    ctx?.dispose();
    builder.dispose();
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
