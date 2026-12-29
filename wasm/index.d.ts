// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

/// <reference lib="esnext.disposable" />

/**
 * Trajectory output row returned by forward solve methods (elevation and
 * deflection in inches).
 */
export interface ForwardTrajectoryRow {
  /** Range from the firing point, in whole feet. */
  readonly rangeFt: number;
  /** Range from the firing point, in yards. */
  readonly rangeYds: number;
  /** Projectile velocity at range, in feet per second. */
  readonly velocityFps: number;
  /** Projectile kinetic energy at range, in foot-pounds. */
  readonly energyFtLbs: number;
  /** Vertical drop/elevation relative to line of sight, in inches. */
  readonly elevationInch: number;
  /** Horizontal deflection relative to line of sight, in inches. */
  readonly deflectionInch: number;
  /** Elapsed time of flight from launch to range, in seconds. */
  readonly timeOfFlightSec: number;
  /** Mach number computed binding-side as velocityFps / speedOfSoundFps (firing-site SOS). */
  readonly mach: number;
}

/**
 * Trajectory output row returned by inverse solve methods (elevation and
 * deflection in MOA sight adjustments).
 */
export interface InverseTrajectoryRow {
  /** Range from the firing point, in whole feet. */
  readonly rangeFt: number;
  /** Range from the firing point, in yards. */
  readonly rangeYds: number;
  /** Projectile velocity at range, in feet per second. */
  readonly velocityFps: number;
  /** Projectile kinetic energy at range, in foot-pounds. */
  readonly energyFtLbs: number;
  /** Required sight elevation angle adjustment, in Minutes of Angle (MOA). */
  readonly elevationMoa: number;
  /** Required windage/deflection angle adjustment, in Minutes of Angle (MOA). */
  readonly deflectionMoa: number;
  /** Elapsed time of flight from launch to range, in seconds. */
  readonly timeOfFlightSec: number;
  /** Mach number computed binding-side as velocityFps / speedOfSoundFps (firing-site SOS). */
  readonly mach: number;
}

/**
 * A discrete wind measurement point along the trajectory.
 */
export interface WindPoint {
  /** Distance downrange from firing site, in feet. */
  readonly rangeFt: number;
  /** Wind origin (direction air blows from), in degrees clockwise from line of fire (0 = headwind, 90 = right-to-left, 180 = tailwind, 270 = left-to-right). */
  readonly originDeg: number;
  /** Wind velocity, in miles per hour. */
  readonly speedMph: number;
  /** Optional altitude of measurement above ground, in feet. */
  readonly heightFt?: number | null;
}

/** Standard drag functions. */
export const DragFunction: {
  readonly G1: 1;
  readonly G2: 2;
  readonly G5: 5;
  readonly G6: 6;
  readonly G7: 7;
  readonly G8: 8;
};

export type DragFunctionValue =
  (typeof DragFunction)[keyof typeof DragFunction];
export type DragFunctionKey = keyof typeof DragFunction;
export type DragFunctionInput = DragFunctionValue | DragFunctionKey;

/** Atmospheric model reference standards for ballistic coefficient. */
export const Atmosphere: {
  readonly ArmyStandardMetro: 0;
  readonly ICAO: 1;
};

export type AtmosphereValue = (typeof Atmosphere)[keyof typeof Atmosphere];
export type AtmosphereKey = keyof typeof Atmosphere;
export type AtmosphereInput = AtmosphereValue | AtmosphereKey;

/** Error thrown when the builder rejects invalid physical configuration inputs. */
export class LobError extends Error {
  readonly code: number;
  constructor(code: number);
}

/** Sequence of numbers, such as an Array or numeric TypedArray. */
export type NumberSequence =
  | readonly number[]
  | Float64Array
  | Float32Array
  | Int32Array
  | Int16Array
  | Int8Array
  | Uint32Array
  | Uint16Array
  | Uint8Array
  | Uint8ClampedArray;

/**
 * Fluent builder for configuring external ballistics simulation parameters.
 */
export class Builder {
  constructor();

  /** Set ballistic coefficient in standard sectional density units (lb/in^2). */
  ballisticCoefficientPsi(value: number): this;

  /** Set reference atmosphere used for ballistic coefficient. */
  bcAtmosphere(value: AtmosphereInput): this;

  /** Set drag model standard used for ballistic coefficient. */
  bcDragFunction(value: DragFunctionInput): this;

  /** Set projectile diameter (caliber), in inches. */
  diameterInch(value: number): this;

  /** Set projectile meplat (tip flat) diameter, in inches. */
  meplatDiameterInch(value: number): this;

  /** Set projectile base diameter, in inches. */
  baseDiameterInch(value: number): this;

  /** Set total projectile length, in inches. */
  lengthInch(value: number): this;

  /** Set projectile nose length, in inches. */
  noseLengthInch(value: number): this;

  /** Set projectile boat-tail length, in inches. */
  tailLengthInch(value: number): this;

  /** Set projectile ogive radius-to-caliber ratio (Rt/R). */
  ogiveRtR(value: number): this;

  /** Load a custom Mach vs Drag coefficient table. */
  machVsDragTable(machs: NumberSequence, drags: NumberSequence): this;

  /** Load stepped ballistic coefficients across velocity bands (fps). */
  bcVelocityBands(fps: NumberSequence, bcs: NumberSequence): this;

  /** Load custom 60-element cubic spline drag table coefficients. */
  splineCoefficients(coefs: NumberSequence): this;

  /** Set projectile mass, in grains. */
  massGrains(value: number): this;

  /** Set projectile muzzle velocity, in feet per second, finite in (0, 65535]. */
  initialVelocityFps(value: number): this;

  /** Set sight height above bore axis, in inches. */
  opticHeightInches(value: number): this;

  /** Set sight centerline lateral offset from bore, in inches. Positive is right (+Z). */
  opticLateralOffsetInches(value: number): this;

  /** Set barrel rifling twist rate, in inches per turn. Positive is right-hand. */
  twistInchesPerTurn(value: number): this;

  /** Set bore sight angle relative to optical axis, in MOA. */
  zeroAngleMoa(value: number): this;

  /** Set bore azimuth angle relative to optical axis, in MOA (+ = aimed right in frame Z, toward a right-offset optic). */
  zeroAzimuthMoa(value: number): this;
  /** Alias for zeroAzimuthMoa. */
  zeroAzimuthMOA(value: number): this;

  /** Set zero distance, in yards. */
  zeroDistanceYds(value: number): this;

  /** Set point of impact offset at zero range, in inches. */
  zeroImpactHeightInches(value: number): this;

  /** Set firing site altitude above sea level, in feet. */
  altitudeOfFiringSiteFt(value: number): this;

  /** Set ambient station air pressure, in inches of mercury (inHg). */
  airPressureInHg(value: number): this;

  /** Set altitude of barometer station, in feet. */
  altitudeOfBarometerFt(value: number): this;

  /** Set ambient temperature, in degrees Fahrenheit. */
  temperatureDegF(value: number): this;

  /** Set altitude of thermometer station, in feet. */
  altitudeOfThermometerFt(value: number): this;

  /** Set ambient relative humidity percentage (0..100). */
  relativeHumidityPercent(value: number): this;

  /** Set wind direction (direction air blows toward) by clock angle (1..12). 12 is tailwind, 3 is left-to-right (toward shooter's right), 6 is headwind, 9 is right-to-left (toward shooter's left). */
  windHeadingClock(value: number): this;

  /** Set wind direction (direction air blows toward), in degrees clockwise from line of fire (0 = tailwind, 90 = left-to-right toward shooter's right, 180 = headwind, 270 = right-to-left toward shooter's left). */
  windHeadingDeg(value: number): this;

  /** Set wind origin (direction air blows from) by clock angle (1..12). 12 = headwind (-X), 3 = right-to-left (-Z), 6 = tailwind (+X), 9 = left-to-right (+Z). */
  windOriginClock(value: number): this;

  /** Set wind origin (direction air blows from) in degrees (-360..360). 0 = headwind (-X), 90 = right-to-left (-Z), 180 = tailwind (+X), 270 = left-to-right (+Z). */
  windOriginDeg(value: number): this;

  /** Set wind speed, in feet per second. */
  windSpeedFps(value: number): this;

  /** Set wind speed, in miles per hour. */
  windSpeedMph(value: number): this;

  /** Set multi-point downrange wind profile (originDeg = direction air blows from). */
  windProfile(points: readonly WindPoint[]): this;

  /** Set multi-point downrange wind profile interpreting originDeg as wind heading (toward). */
  windProfileHeading(points: readonly WindPoint[]): this;

  /** Set atmospheric wind shear power law exponent. */
  windShearExponent(value: number): this;

  /** Set azimuth of line of fire from true North, in degrees (0..360). */
  azimuthDeg(value: number): this;

  /** Set firing location latitude, in degrees (-90..90). */
  latitudeDeg(value: number): this;

  /** Set elevation angle to target above horizontal, in degrees (-90..90). */
  rangeAngleDeg(value: number): this;

  /** Set minimum projectile velocity before trajectory halts, in fps (0..65535). */
  minimumSpeed(value: number): this;

  /** Set minimum projectile kinetic energy before trajectory halts, in ft-lbs (0..65535). */
  minimumEnergy(value: number): this;

  /** Set maximum flight time before trajectory halts, in seconds. */
  maximumTime(value: number): this;

  /** Set spatial integration step size, in inches (0..65535; 0 = default 1-yard step). */
  stepSize(value: number): this;

  /** Reset all configuration values to defaults and release retained array buffers. */
  reset(): this;

  /** Validate configuration and produce a compiled ballistics Context. */
  build(): Context;

  /** Explicitly release WebAssembly resources. Idempotent. */
  dispose(): void;

  /** Alias for {@link dispose} supporting `using` declarations. */
  [Symbol.dispose](): void;
}

/**
 * Compiled ballistic solver context.
 */
export class Context {
  private constructor();

  /** Forward solve for given downrange distances in feet. */
  solveFt(rangesFt: NumberSequence): ForwardTrajectoryRow[];

  /** Forward solve for given downrange distances in yards. */
  solveYds(rangesYd: NumberSequence): ForwardTrajectoryRow[];

  /** Extended Long Range (ELR) forward solve in feet with continuous atmosphere recalculation. */
  solveELRFt(rangesFt: NumberSequence): ForwardTrajectoryRow[];

  /** Extended Long Range (ELR) forward solve in yards with continuous atmosphere recalculation. */
  solveELRYds(rangesYd: NumberSequence): ForwardTrajectoryRow[];

  /** Geometric inverse solve in feet returning MOA sight adjustments. */
  solveInverseFt(rangesFt: NumberSequence): InverseTrajectoryRow[];

  /** Geometric inverse solve in yards returning MOA sight adjustments. */
  solveInverseYds(rangesYd: NumberSequence): InverseTrajectoryRow[];

  /** Extended Long Range (ELR) inverse solve in feet returning MOA adjustments. */
  solveInverseELRFt(rangesFt: NumberSequence): InverseTrajectoryRow[];

  /** Extended Long Range (ELR) inverse solve in yards returning MOA adjustments. */
  solveInverseELRYds(rangesYd: NumberSequence): InverseTrajectoryRow[];

  /** Firing-site speed of sound in fps stored in this context. */
  readonly speedOfSoundFps: number;

  /** Firing-site air density in lb/ft^3 derived from this context. */
  readonly airDensityLbsPerCuFt: number;

  /** Firing-site gravity magnitude in ft/s^2 stored in this context. */
  readonly gravityFpsSq: number;

  /** Computed bore elevation zero angle in MOA. */
  readonly zeroAngleMoa: number;

  /** Computed bore azimuth zero angle in MOA. */
  readonly zeroAzimuthMoa: number;

  /** Computed Miller/Boatright gyroscopic stability factor (Sg), or NaN if unset. */
  readonly stabilityFactor: number;

  /** Computed Litz aerodynamic jump in MOA (0 if no crosswind/spin). */
  readonly aerodynamicJumpMoa: number;

  /** Owned copy of the 60 pre-scaled lob-native drag spline coefficients (BC/atmosphere baked in). */
  splineCoefficients(): Float32Array;

  /** Explicitly release WebAssembly resources. Idempotent. */
  dispose(): void;

  /** Alias for {@link dispose} supporting `using` declarations. */
  [Symbol.dispose](): void;
}

/** Returns the library semantic version string. */
export function version(): string;

export function moaToMil(value: number): number;
export function moaToDeg(value: number): number;
export function moaToIphy(value: number): number;
export function moaToInch(value: number, rangeFt: number): number;
export function milToMoa(value: number): number;
export function milToDeg(value: number): number;
export function milToIphy(value: number): number;
export function milToInch(value: number, rangeFt: number): number;
export function degToMoa(value: number): number;
export function degToMil(value: number): number;
export function inchToMoa(value: number, rangeFt: number): number;
export function inchToMil(value: number, rangeFt: number): number;
export function inchToDeg(value: number, rangeFt: number): number;
export function jToFtLbs(value: number): number;
export function ftLbsToJ(value: number): number;
export function mToYd(value: number): number;
export function ydToFt(value: number): number;
export function mToFt(value: number): number;
export function ftToIn(value: number): number;
export function mmToIn(value: number): number;
export function cmToIn(value: number): number;
export function ydToM(value: number): number;
export function ftToM(value: number): number;
export function ftToYd(value: number): number;
export function inToMm(value: number): number;
export function inToCm(value: number): number;
export function inToFt(value: number): number;
export function paToInHg(value: number): number;
export function mbarToInHg(value: number): number;
export function psiToInHg(value: number): number;
export function lbsToGrain(value: number): number;
export function gToGrain(value: number): number;
export function kgToGrain(value: number): number;
export function kgSqMToPmsi(value: number): number;
export function fpsToMps(value: number): number;
export function mpsToFps(value: number): number;
export function kphToMph(value: number): number;
export function knToMph(value: number): number;
export function msToS(value: number): number;
export function usToS(value: number): number;
export function sToMs(value: number): number;
export function sToUs(value: number): number;
export function degCToDegF(value: number): number;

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
