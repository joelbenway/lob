// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

import assert from "node:assert/strict";
import { test } from "node:test";

const api = await import(
  new URL("../../build/wasm/index.mjs", import.meta.url).href
);
const {
  Atmosphere,
  Builder,
  Context,
  DragFunction,
  degCToDegF,
  ftToYd,
  inchToMoa,
  moaToInch,
  version,
  ydToFt,
} = api;

function makeBuilder() {
  return new Builder()
    .ballisticCoefficientPsi(0.243)
    .bcDragFunction(DragFunction.G7)
    .diameterInch(0.308)
    .massGrains(168)
    .initialVelocityFps(2700)
    .zeroDistanceYds(100);
}

test("version is a semantic version string", () => {
  assert.match(version(), /^\d+\.\d+\.\d+$/);
});

test("builder setters are chainable", () => {
  const builder = new Builder();
  assert.equal(builder.ballisticCoefficientPsi(0.243), builder);
  assert.equal(builder.bcDragFunction("G7"), builder);
  assert.equal(builder.bcAtmosphere(Atmosphere.ICAO), builder);
  assert.equal(builder.initialVelocityFps(2700), builder);
  assert.equal(builder.zeroDistanceYds(100), builder);
  assert.equal(builder.windHeadingClock(3), builder);
  assert.equal(builder.minimumSpeed(1000), builder);
  assert.equal(builder.maximumTime(2), builder);
  const context = builder.build();
  assert.equal(context.solveYds([100]).length, 1);
  context.dispose();
  builder.dispose();
});

test("builder exposes opticLateralOffsetInches", () => {
  const builder = new Builder();
  assert.strictEqual(typeof builder.opticLateralOffsetInches, "function");
  assert.strictEqual(builder.opticLateralOffsetInches(1.5), builder);
  builder.dispose();
});

test("builder exposes zeroAzimuthMoa and zeroAzimuthMOA alias", () => {
  const builder = new Builder();
  assert.strictEqual(typeof builder.zeroAzimuthMoa, "function");
  assert.strictEqual(typeof builder.zeroAzimuthMOA, "function");
  assert.strictEqual(builder.zeroAzimuthMoa(-1.25), builder);
  assert.strictEqual(builder.zeroAzimuthMOA(2.5), builder);
  builder.dispose();
});

test("row-0 deflection equals negative lateral offset in inches", () => {
  const solver = new Builder()
    .initialVelocityFps(2750)
    .ballisticCoefficientPsi(0.372)
    .zeroDistanceYds(100)
    .opticHeightInches(1.5)
    .opticLateralOffsetInches(1.5)
    .build();

  const [row0] = solver.solveYds([0]);
  assert.strictEqual(row0.elevationInch, -1.5);
  // Bullet is at Z=0, sight is at Z=+1.5 in -> bullet is -1.5 in to shooter's left
  assert.strictEqual(row0.deflectionInch, -1.5);
  solver.dispose();
});

test("solveYds returns forward solutions with rows in range order", () => {
  const context = makeBuilder().build();
  const rows = context.solveYds([0, 100, 200, 300]);
  assert.equal(rows.length, 4);
  assert.deepEqual(
    rows.map((row) => row.rangeYds),
    [0, 100, 200, 300],
  );
  for (const row of rows) {
    assert.ok(Number.isFinite(row.velocityFps));
    assert.ok(row.velocityFps > 0);
    assert.ok(Number.isFinite(row.energyFtLbs));
    assert.ok(Number.isFinite(row.elevationInch));
    assert.ok(Number.isFinite(row.deflectionInch));
    assert.ok(Number.isFinite(row.timeOfFlightSec));
    assert.ok(Number.isFinite(row.mach));
    assert.ok(row.mach > 0);
    assert.equal("elevationMoa" in row, false);
  }
  for (let i = 1; i < rows.length; i++) {
    assert.ok(rows[i].velocityFps < rows[i - 1].velocityFps);
  }
  context.dispose();
});

test("solve in feet matches solveYds", () => {
  const context = makeBuilder().build();
  const feet = context.solveFt([0, 300, 600, 900]);
  const yards = context.solveYds([0, 100, 200, 300]);
  assert.equal(feet.length, yards.length);
  for (let i = 0; i < feet.length; i++) {
    assert.equal(feet[i].rangeFt, yards[i].rangeFt);
    assert.equal(feet[i].velocityFps, yards[i].velocityFps);
    assert.equal(feet[i].elevationInch, yards[i].elevationInch);
  }
  context.dispose();
});

test("inverse solutions return MOA adjustments", () => {
  const context = makeBuilder().build();
  const rows = context.solveInverseYds([100, 200, 300]);
  assert.equal(rows.length, 3);
  for (const row of rows) {
    assert.ok(Number.isFinite(row.elevationMoa));
    assert.ok(Number.isFinite(row.deflectionMoa));
    assert.ok(Number.isFinite(row.mach));
    assert.ok(row.mach > 0);
    assert.equal("elevationInch" in row, false);
  }
  context.dispose();
});

test("fractional initialVelocityFps and arrival mach work across solvers", () => {
  const buildAndSolve = (mv) => {
    const context = makeBuilder().initialVelocityFps(mv).build();
    try {
      return {
        fwd: context.solveYds([0, 500]),
        inv: context.solveInverseYds([0, 500]),
      };
    } finally {
      context.dispose();
    }
  };
  const a = buildAndSolve(2700.0);
  const b = buildAndSolve(2700.5);
  assert.equal(b.fwd[0].velocityFps, 2700.5);
  assert.ok(b.fwd[1].velocityFps > a.fwd[1].velocityFps);
  assert.ok(b.fwd[1].elevationInch > a.fwd[1].elevationInch);
  assert.ok(b.fwd[1].mach > a.fwd[1].mach);
  assert.ok(Math.abs(b.inv[1].velocityFps - b.fwd[1].velocityFps) < 1e-12);
  assert.ok(Math.abs(b.inv[1].mach - b.fwd[1].mach) < 1e-12);
});

test("cheap inverse counts zero ranges", () => {
  const context = makeBuilder().build();
  const cheap = context.solveInverseYds([0, 100, 200]);
  assert.equal(cheap.length, 3);
  assert.equal(cheap[0].elevationMoa, 0);
  assert.equal(cheap[0].deflectionMoa, 0);
  context.dispose();
});

test("ELR forward matches fast forward on ordinary trajectories", () => {
  const context = makeBuilder().build();
  const fast = context.solveYds([0, 100, 200, 300]);
  const elr = context.solveELRYds([0, 100, 200, 300]);
  assert.equal(elr.length, fast.length);
  for (let i = 0; i < fast.length; i++) {
    assert.equal(elr[i].rangeYds, fast[i].rangeYds);
    assert.ok(Math.abs(elr[i].velocityFps - fast[i].velocityFps) <= 1);
    assert.ok(Number.isFinite(elr[i].elevationInch));
  }
  context.dispose();
});

test("ELR inverse refines the cheap answer", () => {
  const context = makeBuilder().build();
  const cheap = context.solveInverseYds([100, 200, 300]);
  const elr = context.solveInverseELRYds([100, 200, 300]);
  assert.equal(elr.length, cheap.length);
  for (let i = 0; i < cheap.length; i++) {
    assert.ok(Number.isFinite(elr[i].elevationMoa));
    assert.ok(Math.abs(elr[i].elevationMoa - cheap[i].elevationMoa) < 0.5);
  }
  context.dispose();
});

test("ELR inverse counts zero ranges", () => {
  const context = makeBuilder().build();
  const rows = context.solveInverseELRYds([0, 100, 200]);
  assert.equal(rows.length, 3);
  assert.equal(rows[0].elevationMoa, 0);
  assert.equal(rows[0].deflectionMoa, 0);
  assert.ok(Number.isFinite(rows[1].elevationMoa));
  context.dispose();
});

test("ELR inverse stops at the first unreachable range", () => {
  const context = makeBuilder().build();
  const rows = context.solveInverseELRFt([300, 50000]);
  assert.equal(rows.length, 1);
  assert.ok(Number.isFinite(rows[0].elevationMoa));
  assert.deepEqual(context.solveInverseELRFt([50000]), []);
  context.dispose();
});

test("BC velocity bands build and solve", () => {
  const context = new Builder()
    .ballisticCoefficientPsi(0.25)
    .bcAtmosphere(Atmosphere.ICAO)
    .bcDragFunction("G1")
    .bcVelocityBands([2000, 3000], [0.25, 0.25])
    .diameterInch(0.308)
    .massGrains(168)
    .initialVelocityFps(2700)
    .zeroDistanceYds(100)
    .build();
  assert.equal(context.solveYds([100]).length, 1);
  context.dispose();
});

test("wind profile build and solve", () => {
  const context = makeBuilder()
    .windProfile([
      { rangeFt: 0, originDeg: 90, speedMph: 10, heightFt: 1 },
      { rangeFt: 1000, originDeg: 90, speedMph: 10, heightFt: 10 },
    ])
    .build();
  assert.equal(context.solveYds([100, 200]).length, 2);
  context.dispose();
});

test("unit conversions are exposed", () => {
  assert.ok(Math.abs(ydToFt(100) - 300) < 1e-9);
  assert.ok(Math.abs(ftToYd(300) - 100) < 1e-9);
  assert.ok(Math.abs(degCToDegF(100) - 212) < 1e-9);
  assert.ok(Math.abs(moaToInch(inchToMoa(1, 100), 100) - 1) < 1e-9);
});

test("fall-short trajectories return only reached rows", () => {
  const context = makeBuilder().build();
  const rows = context.solveFt([50000]);
  assert.equal(rows.length, 1);
  assert.ok(rows[0].rangeFt < 50000);
  context.dispose();
});

test("large range lists grow wasm memory safely", () => {
  const context = makeBuilder().build();
  const ranges = Array.from({ length: 200000 }, (_, index) => index);
  const rows = context.solveFt(ranges);
  assert.ok(rows.length > 0);
  assert.ok(rows.length <= ranges.length);
  context.dispose();
});

test("builder can build twice after replacing arrays", () => {
  const builder = makeBuilder()
    .bcVelocityBands([2000, 3000], [0.24, 0.24])
    .diameterInch(0.308)
    .massGrains(168);
  const first = builder.build();
  const firstRow = first.solveYds([300])[0];
  first.dispose();
  builder.bcVelocityBands([2000, 3000], [0.26, 0.26]);
  const second = builder.build();
  const secondRow = second.solveYds([300])[0];
  second.dispose();
  builder.dispose();
  assert.ok(Number.isFinite(firstRow.elevationInch));
  assert.ok(Number.isFinite(secondRow.elevationInch));
  assert.notEqual(firstRow.elevationInch, secondRow.elevationInch);
});

test("reset clears configuration and releases retained arrays", () => {
  const builder = makeBuilder().bcVelocityBands([2000, 3000], [0.24, 0.24]);
  const first = builder.build();
  assert.equal(first.solveYds([100]).length, 1);
  first.dispose();

  builder.reset();
  builder
    .ballisticCoefficientPsi(0.243)
    .bcDragFunction("G7")
    .diameterInch(0.308)
    .massGrains(168)
    .initialVelocityFps(2700)
    .zeroDistanceYds(100)
    .bcVelocityBands([2000, 3000], [0.26, 0.26]);
  const second = builder.build();
  assert.equal(second.solveYds([100]).length, 1);
  second.dispose();
  builder.dispose();
});

test("builder switching drag table modes keeps only the latest curve", () => {
  const switched = makeBuilder()
    .bcVelocityBands([2000, 3000], [0.24, 0.24])
    .machVsDragTable([0, 1.5, 5], [0.2, 0.3, 0.25])
    .splineCoefficients(new Array(60).fill(0.1))
    .bcVelocityBands([2000, 3000], [0.26, 0.26]);
  const switchedCtx = switched.build();
  const switchedRow = switchedCtx.solveYds([300])[0];
  switchedCtx.dispose();
  switched.dispose();

  const fresh = makeBuilder().bcVelocityBands([2000, 3000], [0.26, 0.26]);
  const freshCtx = fresh.build();
  const freshRow = freshCtx.solveYds([300])[0];
  freshCtx.dispose();
  fresh.dispose();

  assert.equal(switchedRow.elevationInch, freshRow.elevationInch);
});

test("failed drag or wind replacement leaves prior valid configuration intact", () => {
  const builder = makeBuilder()
    .bcVelocityBands([2000, 3000], [0.24, 0.24])
    .windProfile([{ rangeFt: 0, originDeg: 90, speedMph: 10 }]);
  const baselineCtx = builder.build();
  const baseline = baselineCtx.solveYds([300])[0];
  baselineCtx.dispose();

  assert.throws(() => builder.machVsDragTable([1.5, 2.0], [0.2]), RangeError);
  assert.throws(
    () => builder.windProfile([{ rangeFt: 0, originDeg: 90, speedMph: NaN }]),
    RangeError,
  );

  const afterErrorCtx = builder.build();
  const afterError = afterErrorCtx.solveYds([300])[0];
  afterErrorCtx.dispose();
  assert.deepEqual(afterError, baseline);

  builder.windProfile([{ rangeFt: 0, originDeg: 90, speedMph: 20 }]);
  const updatedCtx = builder.build();
  const updated = updatedCtx.solveYds([300])[0];
  updatedCtx.dispose();
  builder.dispose();

  assert.notEqual(updated.deflectionInch, baseline.deflectionInch);
});

test("Context cannot be constructed directly", () => {
  assert.throws(() => new api.Context(undefined), /Builder\.build/);
});

test("dispose is idempotent and use after dispose throws", () => {
  const builder = new Builder();
  builder.dispose();
  builder.dispose();
  assert.throws(() => builder.build(), /disposed/);

  const context = makeBuilder().build();
  context.dispose();
  context.dispose();
  assert.throws(() => context.solveYds([100]), /disposed/);
});

test("Builder and Context support Symbol.dispose when available", (t) => {
  if (typeof Symbol.dispose !== "symbol") {
    t.skip("Symbol.dispose is not available");
    return;
  }

  assert.equal(typeof Builder.prototype[Symbol.dispose], "function");
  assert.equal(typeof Context.prototype[Symbol.dispose], "function");

  const builder = makeBuilder();
  const context = builder.build();
  context[Symbol.dispose]();
  context[Symbol.dispose]();
  assert.throws(() => context.solveYds([100]), /disposed/);

  builder[Symbol.dispose]();
  builder[Symbol.dispose]();
  assert.throws(() => builder.build(), /disposed/);
});

test("Context exposes derived accessors and owned splineCoefficients round-trip", () => {
  const ctx = makeBuilder()
    .lengthInch(1.38)
    .twistInchesPerTurn(8)
    .windHeadingClock(3)
    .windSpeedMph(10)
    .altitudeOfFiringSiteFt(5000)
    .temperatureDegF(20)
    .relativeHumidityPercent(80)
    .build();

  assert.ok(Number.isFinite(ctx.speedOfSoundFps));
  assert.notEqual(ctx.speedOfSoundFps, 1116.45);
  assert.ok(ctx.airDensityLbsPerCuFt > 0);
  assert.ok(Number.isFinite(ctx.gravityFpsSq));
  assert.ok(Number.isFinite(ctx.zeroAngleMoa));
  assert.ok(Number.isFinite(ctx.zeroAzimuthMoa));
  assert.ok(Number.isFinite(ctx.stabilityFactor));
  assert.ok(Number.isFinite(ctx.aerodynamicJumpMoa));

  const coefs = ctx.splineCoefficients();
  assert.ok(coefs instanceof Float32Array);
  assert.equal(coefs.length, 60);
  const expectedRows = ctx.solveYds([0, 300, 600]);
  assert.equal(
    expectedRows[2].mach,
    expectedRows[2].velocityFps / ctx.speedOfSoundFps,
  );
  const zeroAngle = ctx.zeroAngleMoa;
  const zeroAz = ctx.zeroAzimuthMoa;
  const saved = Float32Array.from(coefs);
  ctx.dispose();

  // Retained copy stays valid after dispose, and disposed accessors throw.
  assert.deepEqual(coefs, saved);
  assert.throws(() => ctx.speedOfSoundFps, /disposed/);
  assert.throws(() => ctx.airDensityLbsPerCuFt, /disposed/);
  assert.throws(() => ctx.gravityFpsSq, /disposed/);
  assert.throws(() => ctx.zeroAngleMoa, /disposed/);
  assert.throws(() => ctx.zeroAzimuthMoa, /disposed/);
  assert.throws(() => ctx.stabilityFactor, /disposed/);
  assert.throws(() => ctx.aerodynamicJumpMoa, /disposed/);
  assert.throws(() => ctx.splineCoefficients(), /disposed/);

  const rebuilt = new Builder()
    .splineCoefficients(Array.from(coefs))
    .diameterInch(0.308)
    .massGrains(168)
    .lengthInch(1.38)
    .twistInchesPerTurn(8)
    .initialVelocityFps(2700)
    .zeroAngleMoa(zeroAngle)
    .zeroAzimuthMoa(zeroAz)
    .windHeadingClock(3)
    .windSpeedMph(10)
    .altitudeOfFiringSiteFt(5000)
    .temperatureDegF(20)
    .relativeHumidityPercent(80)
    .build();
  const rebuiltRows = rebuilt.solveYds([0, 300, 600]);
  rebuilt.dispose();
  assert.equal(rebuiltRows[2].velocityFps, expectedRows[2].velocityFps);
  assert.equal(rebuiltRows[2].timeOfFlightSec, expectedRows[2].timeOfFlightSec);

  const plain = new Builder()
    .ballisticCoefficientPsi(0.243)
    .initialVelocityFps(2700)
    .zeroAngleMoa(5)
    .build();
  assert.ok(Number.isNaN(plain.stabilityFactor));
  assert.equal(plain.aerodynamicJumpMoa, 0);
  plain.dispose();
});

test("windOriginClock, windOriginDeg, and windProfileOrigin match opposite heading", () => {
  const c1 = makeBuilder().windOriginClock(12).windSpeedMph(10).build();
  const c2 = makeBuilder().windHeadingClock(6).windSpeedMph(10).build();
  assert.deepEqual(c1.solveYds([300]), c2.solveYds([300]));
  c1.dispose();
  c2.dispose();

  const d1 = makeBuilder().windOriginDeg(90).windSpeedMph(10).build();
  const d2 = makeBuilder().windHeadingDeg(270).windSpeedMph(10).build();
  assert.deepEqual(d1.solveYds([300]), d2.solveYds([300]));
  d1.dispose();
  d2.dispose();

  const p1 = makeBuilder()
    .windProfile([{ rangeFt: 0, originDeg: 90, speedMph: 10 }])
    .build();
  const p2 = makeBuilder().windOriginDeg(90).windSpeedMph(10).build();
  assert.deepEqual(p1.solveYds([0, 300]), p2.solveYds([0, 300]));
  assert.ok(p1.solveYds([300])[0].deflectionInch < 0);
  p1.dispose();
  p2.dispose();

  for (const badDeg of [360.1, -360.1, 450]) {
    const bo = makeBuilder().windOriginDeg(badDeg).windSpeedMph(10);
    const bh = makeBuilder().windHeadingDeg(badDeg).windSpeedMph(10);
    assert.throws(() => bo.build(), /wind/i);
    assert.throws(() => bh.build(), /wind/i);
    bo.dispose();
    bh.dispose();
  }
  const legacy = makeBuilder();
  assert.throws(
    () => legacy.windProfile([{ rangeFt: 0, headingDeg: 90, speedMph: 10 }]),
    /headingDeg|unknown/i,
  );
  legacy.dispose();
});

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
