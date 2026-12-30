// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

// Byte layout for fuzz_builder_config:
//   [0]     mode (uint8_t): lifecycle variant bitflags
//             bit 0 (0x01): LobBuilderCopy(&copy, &builder), build copy & check
//             bit 1 (0x02): LobBuilderReset(&builder), re-populate minimal
//                           valid config, rebuild & check
//             bit 2 (0x04): double LobBuilderBuild(&builder, &ctx2) & check
//             bit 3 (0x08): exercise null-pointer no-op calls on Init/Destroy/
//                           Copy/Reset/Build/setter
//   [1..8]  mask (uint64_t, little-endian): bits 0..36 select which of the 37
//             scalar setters in include/lob/lob.h to invoke (in bit order):
//              0: LobBuilderBallisticCoefficientPsi(double)
//              1: LobBuilderBCAtmosphere(LobAtmosphereReferenceT)
//              2: LobBuilderBCDragFunction(LobDragFunctionT)
//              3: LobBuilderDiameterInch(double)
//              4: LobBuilderMeplatDiameterInch(double)
//              5: LobBuilderBaseDiameterInch(double)
//              6: LobBuilderLengthInch(double)
//              7: LobBuilderNoseLengthInch(double)
//              8: LobBuilderTailLengthInch(double)
//              9: LobBuilderOgiveRtR(double)
//             10: LobBuilderMassGrains(double)
//             11: LobBuilderInitialVelocityFps(double)
//             12: LobBuilderOpticHeightInches(double)
//             13: LobBuilderOpticLateralOffsetInches(double)
//             14: LobBuilderTwistInchesPerTurn(double)
//             15: LobBuilderZeroAngleMOA(double)
//             16: LobBuilderZeroAzimuthMOA(double)
//             17: LobBuilderZeroDistanceYds(double)
//             18: LobBuilderZeroImpactHeightInches(double)
//             19: LobBuilderAltitudeOfFiringSiteFt(double)
//             20: LobBuilderAirPressureInHg(double)
//             21: LobBuilderAltitudeOfBarometerFt(double)
//             22: LobBuilderTemperatureDegF(double)
//             23: LobBuilderAltitudeOfThermometerFt(double)
//             24: LobBuilderRelativeHumidityPercent(double)
//             25: LobBuilderWindHeading(LobClockAngleT)
//             26: LobBuilderWindHeadingDeg(double)
//             27: LobBuilderWindSpeedFps(double)
//             28: LobBuilderWindSpeedMph(double)
//             29: LobBuilderWindShearExponent(double)
//             30: LobBuilderAzimuthDeg(double)
//             31: LobBuilderLatitudeDeg(double)
//             32: LobBuilderRangeAngleDeg(double)
//             33: LobBuilderMinimumSpeed(uint16_t)
//             34: LobBuilderMinimumEnergy(uint16_t)
//             35: LobBuilderMaximumTime(double)
//             36: LobBuilderStepSize(uint16_t)
//   [9..]   stream of typed arguments for each set bit in `mask` (in ascending
//             bit order): ReadDouble() for double, ReadU16() for uint16_t,
//             ReadU8() for 1-byte enum typedefs.

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>

#include "fuzz_common.hpp"
#include "lob/lob.h"

namespace {

enum class SetterKind : uint8_t { kDouble, kU16, kU8 };

struct ScalarSetterEntry {
  SetterKind kind;
  LobBuilder* (*fn_double)(LobBuilder*, double);
  LobBuilder* (*fn_u16)(LobBuilder*, uint16_t);
  LobBuilder* (*fn_u8)(LobBuilder*, uint8_t);
};

constexpr ScalarSetterEntry DoubleSetter(LobBuilder* (*fn)(LobBuilder*,
                                                           double)) noexcept {
  return {SetterKind::kDouble, fn, nullptr, nullptr};
}

constexpr ScalarSetterEntry U16Setter(LobBuilder* (*fn)(LobBuilder*,
                                                        uint16_t)) noexcept {
  return {SetterKind::kU16, nullptr, fn, nullptr};
}

constexpr ScalarSetterEntry U8Setter(LobBuilder* (*fn)(LobBuilder*,
                                                       uint8_t)) noexcept {
  return {SetterKind::kU8, nullptr, nullptr, fn};
}

const std::array<ScalarSetterEntry, 39U> kScalarSetters = {{
    DoubleSetter(&LobBuilderBallisticCoefficientPsi),   // 0
    U8Setter(&LobBuilderBCAtmosphere),                  // 1
    U8Setter(&LobBuilderBCDragFunction),                // 2
    DoubleSetter(&LobBuilderDiameterInch),              // 3
    DoubleSetter(&LobBuilderMeplatDiameterInch),        // 4
    DoubleSetter(&LobBuilderBaseDiameterInch),          // 5
    DoubleSetter(&LobBuilderLengthInch),                // 6
    DoubleSetter(&LobBuilderNoseLengthInch),            // 7
    DoubleSetter(&LobBuilderTailLengthInch),            // 8
    DoubleSetter(&LobBuilderOgiveRtR),                  // 9
    DoubleSetter(&LobBuilderMassGrains),                // 10
    DoubleSetter(&LobBuilderInitialVelocityFps),        // 11
    DoubleSetter(&LobBuilderOpticHeightInches),         // 12
    DoubleSetter(&LobBuilderOpticLateralOffsetInches),  // 13
    DoubleSetter(&LobBuilderTwistInchesPerTurn),        // 14
    DoubleSetter(&LobBuilderZeroAngleMOA),              // 15
    DoubleSetter(&LobBuilderZeroAzimuthMOA),            // 16
    DoubleSetter(&LobBuilderZeroDistanceYds),           // 17
    DoubleSetter(&LobBuilderZeroImpactHeightInches),    // 18
    DoubleSetter(&LobBuilderAltitudeOfFiringSiteFt),    // 19
    DoubleSetter(&LobBuilderAirPressureInHg),           // 20
    DoubleSetter(&LobBuilderAltitudeOfBarometerFt),     // 21
    DoubleSetter(&LobBuilderTemperatureDegF),           // 22
    DoubleSetter(&LobBuilderAltitudeOfThermometerFt),   // 23
    DoubleSetter(&LobBuilderRelativeHumidityPercent),   // 24
    U8Setter(&LobBuilderWindHeading),                   // 25
    DoubleSetter(&LobBuilderWindHeadingDeg),            // 26
    DoubleSetter(&LobBuilderWindSpeedFps),              // 27
    DoubleSetter(&LobBuilderWindSpeedMph),              // 28
    DoubleSetter(&LobBuilderWindShearExponent),         // 29
    DoubleSetter(&LobBuilderAzimuthDeg),                // 30
    DoubleSetter(&LobBuilderLatitudeDeg),               // 31
    DoubleSetter(&LobBuilderRangeAngleDeg),             // 32
    U16Setter(&LobBuilderMinimumSpeed),                 // 33
    U16Setter(&LobBuilderMinimumEnergy),                // 34
    DoubleSetter(&LobBuilderMaximumTime),               // 35
    U16Setter(&LobBuilderStepSize),                     // 36
    U8Setter(&LobBuilderWindOrigin),                    // 37
    DoubleSetter(&LobBuilderWindOriginDeg),             // 38
}};

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  lob_fuzz::ByteReader reader(data, size);
  const uint8_t mode = reader.ReadU8();
  const uint64_t mask = reader.ReadU64();

  LobBuilder builder;
  LobBuilderInit(&builder);

  for (size_t bit = 0U; bit < kScalarSetters.size(); ++bit) {
    if ((mask & (uint64_t{1} << bit)) == 0U) {
      continue;
    }
    const ScalarSetterEntry& entry = kScalarSetters[bit];
    switch (entry.kind) {
      case SetterKind::kDouble:
        entry.fn_double(&builder, reader.ReadDouble());
        break;
      case SetterKind::kU16:
        entry.fn_u16(&builder, reader.ReadU16());
        break;
      case SetterKind::kU8:
        entry.fn_u8(&builder, reader.ReadU8());
        break;
    }
  }

  LobContext ctx{};
  LobBuilderBuild(&builder, &ctx);
  lob_fuzz::CheckBuiltContextAndSolve(ctx);

  if ((mode & 0x01U) != 0U) {
    LobBuilder copy;
    LobBuilderInit(&copy);
    LobBuilderCopy(&copy, &builder);
    LobContext copy_ctx{};
    LobBuilderBuild(&copy, &copy_ctx);
    lob_fuzz::CheckBuiltContextAndSolve(copy_ctx);
    LobBuilderDestroy(&copy);
  }

  if ((mode & 0x04U) != 0U) {
    LobContext ctx2{};
    LobBuilderBuild(&builder, &ctx2);
    lob_fuzz::CheckBuiltContextAndSolve(ctx2);
  }

  if ((mode & 0x02U) != 0U) {
    if (LobBuilderReset(&builder) != &builder) {
      std::abort();
    }
    LobBuilderBallisticCoefficientPsi(&builder, 0.5);
    LobBuilderInitialVelocityFps(&builder, 2700.0);
    LobBuilderZeroDistanceYds(&builder, 100.0);
    LobContext reset_ctx{};
    LobBuilderBuild(&builder, &reset_ctx);
    if (LobContextError(&reset_ctx) != kLobErrorNone) {
      std::abort();
    }
    lob_fuzz::CheckBuiltContextAndSolve(reset_ctx);
  }

  if ((mode & 0x08U) != 0U) {
    LobBuilderInit(nullptr);
    LobBuilderDestroy(nullptr);
    LobBuilderCopy(nullptr, &builder);
    LobBuilderCopy(&builder, nullptr);
    LobBuilderCopy(nullptr, nullptr);
    if (LobBuilderReset(nullptr) != nullptr) {
      std::abort();
    }
    LobBuilderBuild(nullptr, &ctx);
    LobBuilderBuild(&builder, nullptr);
    LobBuilderBuild(nullptr, nullptr);
    if (LobBuilderBallisticCoefficientPsi(nullptr, 0.5) != nullptr) {
      std::abort();
    }
  }

  LobBuilderDestroy(&builder);
  return 0;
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
