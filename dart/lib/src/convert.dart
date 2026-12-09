// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

import 'backend.dart';
import 'validation.dart';

// @addtogroup api_dart
// @{

// @cond INTERNAL
double _unary(double Function(double) convert, double value) =>
    convert(requireFiniteDouble(value, 'value'));

double _binaryRange(
  double Function(double, double) convert,
  double value,
  double rangeFt,
) => convert(
  requireFiniteDouble(value, 'value'),
  requireFiniteDouble(rangeFt, 'rangeFt'),
);
// @endcond

/// Converts minutes of angle (MOA) to milliradians (MIL).
double moaToMil(double value) => _unary(lobBackend.moaToMil, value);

/// Converts minutes of angle (MOA) to degrees.
double moaToDeg(double value) => _unary(lobBackend.moaToDeg, value);

/// Converts minutes of angle (MOA) to inches per hundred yards (IPHY).
double moaToIphy(double value) => _unary(lobBackend.moaToIphy, value);

/// Converts minutes of angle (MOA) to projected inches at [rangeFt] feet.
double moaToInch(double value, double rangeFt) =>
    _binaryRange(lobBackend.moaToInch, value, rangeFt);

/// Converts milliradians (MIL) to minutes of angle (MOA).
double milToMoa(double value) => _unary(lobBackend.milToMoa, value);

/// Converts milliradians (MIL) to degrees.
double milToDeg(double value) => _unary(lobBackend.milToDeg, value);

/// Converts milliradians (MIL) to inches per hundred yards (IPHY).
double milToIphy(double value) => _unary(lobBackend.milToIphy, value);

/// Converts milliradians (MIL) to projected inches at [rangeFt] feet.
double milToInch(double value, double rangeFt) =>
    _binaryRange(lobBackend.milToInch, value, rangeFt);

/// Converts degrees to minutes of angle (MOA).
double degToMoa(double value) => _unary(lobBackend.degToMoa, value);

/// Converts degrees to milliradians (MIL).
double degToMil(double value) => _unary(lobBackend.degToMil, value);

/// Converts projected inches at [rangeFt] feet to minutes of angle (MOA).
double inchToMoa(double value, double rangeFt) =>
    _binaryRange(lobBackend.inchToMoa, value, rangeFt);

/// Converts projected inches at [rangeFt] feet to milliradians (MIL).
double inchToMil(double value, double rangeFt) =>
    _binaryRange(lobBackend.inchToMil, value, rangeFt);

/// Converts projected inches at [rangeFt] feet to degrees.
double inchToDeg(double value, double rangeFt) =>
    _binaryRange(lobBackend.inchToDeg, value, rangeFt);

/// Converts joules to foot-pounds.
double jToFtLbs(double value) => _unary(lobBackend.jToFtLbs, value);

/// Converts foot-pounds to joules.
double ftLbsToJ(double value) => _unary(lobBackend.ftLbsToJ, value);

/// Converts meters to yards.
double mToYd(double value) => _unary(lobBackend.mToYd, value);

/// Converts yards to feet.
double ydToFt(double value) => _unary(lobBackend.ydToFt, value);

/// Converts meters to feet.
double mToFt(double value) => _unary(lobBackend.mToFt, value);

/// Converts feet to inches.
double ftToIn(double value) => _unary(lobBackend.ftToIn, value);

/// Converts millimeters to inches.
double mmToIn(double value) => _unary(lobBackend.mmToIn, value);

/// Converts centimeters to inches.
double cmToIn(double value) => _unary(lobBackend.cmToIn, value);

/// Converts yards to meters.
double ydToM(double value) => _unary(lobBackend.ydToM, value);

/// Converts feet to meters.
double ftToM(double value) => _unary(lobBackend.ftToM, value);

/// Converts feet to yards.
double ftToYd(double value) => _unary(lobBackend.ftToYd, value);

/// Converts inches to millimeters.
double inToMm(double value) => _unary(lobBackend.inToMm, value);

/// Converts inches to centimeters.
double inToCm(double value) => _unary(lobBackend.inToCm, value);

/// Converts inches to feet.
double inToFt(double value) => _unary(lobBackend.inToFt, value);

/// Converts pascals to inches of mercury (inHg).
double paToInHg(double value) => _unary(lobBackend.paToInHg, value);

/// Converts millibars to inches of mercury (inHg).
double mbarToInHg(double value) => _unary(lobBackend.mbarToInHg, value);

/// Converts pounds per square inch (PSI) to inches of mercury (inHg).
double psiToInHg(double value) => _unary(lobBackend.psiToInHg, value);

/// Converts pounds to grains.
double lbsToGrain(double value) => _unary(lobBackend.lbsToGrain, value);

/// Converts grams to grains.
double gToGrain(double value) => _unary(lobBackend.gToGrain, value);

/// Converts kilograms to grains.
double kgToGrain(double value) => _unary(lobBackend.kgToGrain, value);

/// Converts kilograms per square meter to pounds mass per square inch.
double kgSqMToPmsi(double value) => _unary(lobBackend.kgSqMToPmsi, value);

/// Converts feet per second to meters per second.
double fpsToMps(double value) => _unary(lobBackend.fpsToMps, value);

/// Converts meters per second to feet per second.
double mpsToFps(double value) => _unary(lobBackend.mpsToFps, value);

/// Converts kilometers per hour to miles per hour.
double kphToMph(double value) => _unary(lobBackend.kphToMph, value);

/// Converts knots to miles per hour.
double knToMph(double value) => _unary(lobBackend.knToMph, value);

/// Converts milliseconds to seconds.
double msToS(double value) => _unary(lobBackend.msToS, value);

/// Converts microseconds to seconds.
double usToS(double value) => _unary(lobBackend.usToS, value);

/// Converts seconds to milliseconds.
double sToMs(double value) => _unary(lobBackend.sToMs, value);

/// Converts seconds to microseconds.
double sToUs(double value) => _unary(lobBackend.sToUs, value);

/// Converts degrees Celsius to degrees Fahrenheit.
double degCToDegF(double value) => _unary(lobBackend.degCToDegF, value);

// @}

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
