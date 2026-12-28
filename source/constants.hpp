// Copyright (c) 2025  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

#pragma once

#include <cstdint>

namespace lob {
constexpr double kPi = 3.14159265358979323846;
constexpr int32_t kDegreesPerTurn = 360;
constexpr double kStandardGravityFtPerSecSq = 32.17405;
constexpr double kWindReferenceHeightFt = 1.0;
constexpr double kAbsoluteZeroDegF = -459.67;

namespace isa {
constexpr double kSeaLevelDegF = 59.0;
constexpr double kSeaLevelHumidityPercent = 0.0;
constexpr double kSeaLevelPressureInHg = 29.92;
constexpr double kSeaLevelAirDensityLbsPerCuFt = 0.0764742;
constexpr double kSeaLevelSpeedOfSoundFps = 1116.45;
constexpr double kLapseDegFPerFt = 0.00356616;
constexpr double kTropopauseAltitudeFt = 36'090.0;
constexpr double kStratosphereAltitudeFt = 65'617.0;
constexpr double kMinimumTempDegF = -69.7;
constexpr double kGasConstantAir = 1716.46;  // ft·lbf / (slug·°R)

constexpr double kHydrostaticExponent =
    (kStandardGravityFtPerSecSq / (kGasConstantAir * kLapseDegFPerFt)) - 1.0;
constexpr double kBarometricExponent = kHydrostaticExponent + 1.0;
}  // namespace isa

constexpr double kArmySeaLevelAirDensityLbsPerCuFt = 0.0751265;
constexpr double kArmyToIcaoBcConversionFactor =
    kArmySeaLevelAirDensityLbsPerCuFt / isa::kSeaLevelAirDensityLbsPerCuFt;
constexpr double kAngularVelocityOfEarthRadPerSec = 7.292115E-5;

namespace gravity {
constexpr double kFeetToMeters = 0.3048;
constexpr double kStandardGravityMps2 =
    kStandardGravityFtPerSecSq * kFeetToMeters;
// WGS 84 Somigliana normal gravity constants
constexpr double kWgs84EquatorialMps2 = 9.7803253359;
constexpr double kWgs84FormulaK = 0.00193185265241;
constexpr double kWgs84EccentricitySq = 0.00669437999014;
// Cassinis height dependence coefficients (m, s)
constexpr double kCassinisA1 = 3.0877e-6;
constexpr double kCassinisA2 = 0.0044e-6;
constexpr double kCassinisB = 7.2e-13;
// Defensive floor preventing sign inversion on pathological/fuzz states
constexpr double kMinGravityScale = 0.5;
}  // namespace gravity
}  // namespace lob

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
