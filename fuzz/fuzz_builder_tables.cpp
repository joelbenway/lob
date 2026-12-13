// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

// Byte layout for fuzz_builder_tables:
//   [0]     override_mask (uint8_t): optional overrides on the valid baseline
//             projectile (v0=2700, zero=100, BC=0.425, dia=0.308, mass=168):
//             bit 0 (0x01): LobBuilderBCDragFunction(ReadU8())
//             bit 1 (0x02): LobBuilderBCAtmosphere(ReadU8())
//             bit 2 (0x04): LobBuilderWindShearExponent(ReadDouble())
//             bit 3 (0x08): LobBuilderRangeAngleDeg(ReadDouble())
//             bit 4 (0x10): LobBuilderStepSize(ReadU16())
//             bit 5 (0x20): LobBuilderMaximumTime(ReadDouble())
//   [1]     table_ops (uint8_t): drag-table and wind-profile operations
//             bits 0..1: op0 drag-source (0=None, 1=SplineFitTable,
//                        2=BCVelocityBands, 3=SplineCoefficients)
//             bits 2..3: op1 drag-source (same encoding; tests override order)
//             bit 4 (0x10): invoke LobBuilderWindProfile
//             bit 5 (0x20): pass nullptr for op0 array pointer(s)
//             bit 6 (0x40): pass nullptr for op1 array pointer(s)
//             bit 7 (0x80): pass nullptr for LobBuilderWindProfile ppoints
//   [2]     lifecycle_mask (uint8_t): builder lifecycle & extra checks
//             bit 0 (0x01): LobBuilderCopy(&copy, &builder), build copy & check
//             bit 1 (0x02): LobBuilderReset(&builder), re-populate minimal
//                           valid config, rebuild & check
//             bit 2 (0x04): double LobBuilderBuild(&builder, &ctx2) & check
//             bit 3 (0x08): exercise null-pointer defensive calls on table/wind
//                           setters
//             bit 4 (0x10): invoke LobBuilderBCDragFunction(ReadU8()) after
//                           drag-source ops
//   [3..]   stream of arguments in order:
//             1. Enabled override_mask fields (ascending bit order 0..5)
//             2. op0 arguments (if op0 != 0):
//                  SplineFitTable / BCVelocityBands: count = ReadCount(64),
//                    followed by `count` (x, y) ReadFloat() pairs when non-null
//                  SplineCoefficients: 60 ReadFloat() values when non-null
//             3. op1 arguments (if op1 != 0): same encoding
//             4. Post-op BCDragFunction U8 (if lifecycle_mask & 0x10)
//             5. WindProfile arguments (if table_ops & 0x10):
//                  count = ReadCount(64), followed by `count` quads of
//                  {range_ft, heading_deg, speed_mph, height_ft} via
//                  ReadDouble() when non-null

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <vector>

#include "fuzz_common.hpp"
#include "lob/lob.h"

namespace {

constexpr size_t kMaxTableCount = 64U;
constexpr size_t kMaxWindCount = 64U;
constexpr size_t kNativeCoefCount =
    static_cast<size_t>(LOB_SPLINE_SEGMENTS) * 4U;

enum class DragOp : uint8_t {
  kNone = 0U,
  kSplineFitTable = 1U,
  kBCVelocityBands = 2U,
  kSplineCoefficients = 3U,
};

void ApplyBaselineOverrides(LobBuilder* builder, uint8_t override_mask,
                            lob_fuzz::ByteReader* reader) noexcept {
  if ((override_mask & 0x01U) != 0U) {
    LobBuilderBCDragFunction(builder, reader->ReadU8());
  }
  if ((override_mask & 0x02U) != 0U) {
    LobBuilderBCAtmosphere(builder, reader->ReadU8());
  }
  if ((override_mask & 0x04U) != 0U) {
    LobBuilderWindShearExponent(builder, reader->ReadDouble());
  }
  if ((override_mask & 0x08U) != 0U) {
    LobBuilderRangeAngleDeg(builder, reader->ReadDouble());
  }
  if ((override_mask & 0x10U) != 0U) {
    LobBuilderStepSize(builder, reader->ReadU16());
  }
  if ((override_mask & 0x20U) != 0U) {
    LobBuilderMaximumTime(builder, reader->ReadDouble());
  }
}

void ApplyDragOp(LobBuilder* builder, DragOp op, bool pass_null,
                 lob_fuzz::ByteReader* reader, std::vector<float>* custom_machs,
                 std::vector<float>* custom_drags, std::vector<float>* bc_fps,
                 std::vector<float>* bc_vals,
                 std::vector<float>* native_coefs) {
  switch (op) {
    case DragOp::kNone:
      return;
    case DragOp::kSplineFitTable: {
      const size_t count = reader->ReadCount(kMaxTableCount);
      if (pass_null) {
        LobBuilderSplineFitTable(builder, nullptr, nullptr, count);
        return;
      }
      custom_machs->resize(count);
      custom_drags->resize(count);
      for (size_t i = 0U; i < count; ++i) {
        (*custom_machs)[i] = reader->ReadFloat();
        (*custom_drags)[i] = reader->ReadFloat();
      }
      LobBuilderSplineFitTable(builder, custom_machs->data(),
                               custom_drags->data(), custom_machs->size());
      return;
    }
    case DragOp::kBCVelocityBands: {
      const size_t count = reader->ReadCount(kMaxTableCount);
      if (pass_null) {
        LobBuilderBCVelocityBands(builder, nullptr, nullptr, count);
        return;
      }
      bc_fps->resize(count);
      bc_vals->resize(count);
      for (size_t i = 0U; i < count; ++i) {
        (*bc_fps)[i] = reader->ReadFloat();
        (*bc_vals)[i] = reader->ReadFloat();
      }
      LobBuilderBCVelocityBands(builder, bc_fps->data(), bc_vals->data(),
                                bc_fps->size());
      return;
    }
    case DragOp::kSplineCoefficients: {
      if (pass_null) {
        LobBuilderSplineCoefficients(builder, nullptr);
        return;
      }
      native_coefs->resize(kNativeCoefCount);
      for (size_t i = 0U; i < kNativeCoefCount; ++i) {
        (*native_coefs)[i] = reader->ReadFloat();
      }
      LobBuilderSplineCoefficients(builder, native_coefs->data());
      return;
    }
  }
}

void CheckNullTableAndWindCalls(LobBuilder* builder) noexcept {
  const std::array<float, 2U> kPairA = {{0.0F, 5.0F}};
  const std::array<float, 2U> kPairB = {{0.2F, 0.3F}};
  const std::array<float, kNativeCoefCount> kCoefs = {{0.2F}};
  const std::array<LobWindPoint, 1U> kWind = {{{0.0, 90.0, 10.0, 6.0}}};

  if (LobBuilderSplineFitTable(nullptr, kPairA.data(), kPairB.data(),
                               kPairA.size()) != nullptr ||
      LobBuilderSplineFitTable(builder, nullptr, kPairB.data(),
                               kPairA.size()) != builder ||
      LobBuilderSplineFitTable(builder, kPairA.data(), nullptr,
                               kPairA.size()) != builder) {
    std::abort();
  }
  if (LobBuilderBCVelocityBands(nullptr, kPairA.data(), kPairB.data(),
                                kPairA.size()) != nullptr ||
      LobBuilderBCVelocityBands(builder, nullptr, kPairB.data(),
                                kPairA.size()) != builder ||
      LobBuilderBCVelocityBands(builder, kPairA.data(), nullptr,
                                kPairA.size()) != builder) {
    std::abort();
  }
  if (LobBuilderSplineCoefficients(nullptr, kCoefs.data()) != nullptr ||
      LobBuilderSplineCoefficients(builder, nullptr) != builder) {
    std::abort();
  }
  if (LobBuilderWindProfile(nullptr, kWind.data(), kWind.size()) != nullptr ||
      LobBuilderWindProfile(builder, nullptr, kWind.size()) != builder) {
    std::abort();
  }
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  lob_fuzz::ByteReader reader(data, size);
  const uint8_t override_mask = reader.ReadU8();
  const uint8_t table_ops = reader.ReadU8();
  const uint8_t lifecycle_mask = reader.ReadU8();

  // Keep all borrowed array buffers alive until after LobBuilderBuild() returns
  // on both the primary builder and any copied builder.
  std::vector<float> custom_machs;
  std::vector<float> custom_drags;
  std::vector<float> bc_fps;
  std::vector<float> bc_vals;
  std::vector<float> native_coefs;
  std::vector<LobWindPoint> wind_pts;

  LobBuilder builder;
  LobBuilderInit(&builder);
  LobBuilderInitialVelocityFps(&builder, 2700U);
  LobBuilderZeroDistanceYds(&builder, 100.0);
  LobBuilderBallisticCoefficientPsi(&builder, 0.425);
  LobBuilderDiameterInch(&builder, 0.308);
  LobBuilderMassGrains(&builder, 168.0);

  ApplyBaselineOverrides(&builder, override_mask, &reader);

  const auto op0 = static_cast<DragOp>(table_ops & 0x03U);
  const auto op1 = static_cast<DragOp>((table_ops >> 2U) & 0x03U);
  ApplyDragOp(&builder, op0, (table_ops & 0x20U) != 0U, &reader, &custom_machs,
              &custom_drags, &bc_fps, &bc_vals, &native_coefs);
  ApplyDragOp(&builder, op1, (table_ops & 0x40U) != 0U, &reader, &custom_machs,
              &custom_drags, &bc_fps, &bc_vals, &native_coefs);

  if ((lifecycle_mask & 0x10U) != 0U) {
    LobBuilderBCDragFunction(&builder, reader.ReadU8());
  }

  if ((table_ops & 0x10U) != 0U) {
    const size_t wind_count = reader.ReadCount(kMaxWindCount);
    if ((table_ops & 0x80U) != 0U) {
      LobBuilderWindProfile(&builder, nullptr, wind_count);
    } else {
      wind_pts.resize(wind_count);
      for (size_t i = 0U; i < wind_count; ++i) {
        wind_pts[i].range_ft = reader.ReadDouble();
        wind_pts[i].heading_deg = reader.ReadDouble();
        wind_pts[i].speed_mph = reader.ReadDouble();
        wind_pts[i].height_ft = reader.ReadDouble();
      }
      LobBuilderWindProfile(&builder, wind_pts.data(), wind_pts.size());
    }
  }

  LobContext ctx{};
  LobBuilderBuild(&builder, &ctx);
  lob_fuzz::CheckBuiltContextAndSolve(ctx);

  if ((lifecycle_mask & 0x01U) != 0U) {
    LobBuilder copy;
    LobBuilderInit(&copy);
    LobBuilderCopy(&copy, &builder);
    LobContext copy_ctx{};
    LobBuilderBuild(&copy, &copy_ctx);
    lob_fuzz::CheckBuiltContextAndSolve(copy_ctx);
    LobBuilderDestroy(&copy);
  }

  if ((lifecycle_mask & 0x04U) != 0U) {
    LobContext ctx2{};
    LobBuilderBuild(&builder, &ctx2);
    lob_fuzz::CheckBuiltContextAndSolve(ctx2);
  }

  if ((lifecycle_mask & 0x08U) != 0U) {
    CheckNullTableAndWindCalls(&builder);
    LobContext null_wind_ctx{};
    LobBuilderBuild(&builder, &null_wind_ctx);
    lob_fuzz::CheckBuiltContextAndSolve(null_wind_ctx);
  }

  if ((lifecycle_mask & 0x02U) != 0U) {
    if (LobBuilderReset(&builder) != &builder) {
      std::abort();
    }
    LobBuilderBallisticCoefficientPsi(&builder, 0.5);
    LobBuilderInitialVelocityFps(&builder, 2700U);
    LobBuilderZeroDistanceYds(&builder, 100.0);
    LobContext reset_ctx{};
    LobBuilderBuild(&builder, &reset_ctx);
    if (LobContextError(&reset_ctx) != kLobErrorNone) {
      std::abort();
    }
    lob_fuzz::CheckBuiltContextAndSolve(reset_ctx);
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
