// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

#include "wind.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <limits>

#include "cartesian.hpp"
#include "eng_units.hpp"
#include "lob/lob.h"
#include "ode.hpp"

namespace tests {

namespace {

lob::TrajectoryStateT MakeStateAtPosition(double x_ft, double y_ft) {
  return {lob::CartesianT<lob::FeetT>(lob::FeetT(x_ft), lob::FeetT(y_ft),
                                      lob::FeetT(0.0)),
          lob::CartesianT<lob::FpsT>(lob::FpsT(0.0), lob::FpsT(0.0),
                                     lob::FpsT(0.0))};
}

void ExpectSamplerNearGetWind(const LobContext& ctx, lob::WindSampler* psampler,
                              double x_ft, double y_ft, double rel_tol) {
  const lob::TrajectoryStateT kState = MakeStateAtPosition(x_ft, y_ft);
  const lob::CartesianT<lob::FpsT> kExact = lob::GetWind(ctx, kState);
  const lob::CartesianT<lob::FpsT> kApprox = psampler->Sample(kState);
  EXPECT_NEAR(kApprox.X().Value(), kExact.X().Value(),
              (rel_tol * std::abs(kExact.X().Value())) + rel_tol);
  EXPECT_NEAR(kApprox.Y().Value(), kExact.Y().Value(),
              (rel_tol * std::abs(kExact.Y().Value())) + rel_tol);
  EXPECT_NEAR(kApprox.Z().Value(), kExact.Z().Value(),
              (rel_tol * std::abs(kExact.Z().Value())) + rel_tol);
}

void ExpectSamplerMatchesGetWindAt(const LobContext& ctx, double x_ft,
                                   double y_ft, double tol) {
  lob::WindSampler sampler(ctx);
  const lob::TrajectoryStateT kState = MakeStateAtPosition(x_ft, y_ft);
  const lob::CartesianT<lob::FpsT> kGot = sampler.Sample(kState);
  const lob::CartesianT<lob::FpsT> kExpected = lob::GetWind(ctx, kState);
  EXPECT_NEAR(kGot.X().Value(), kExpected.X().Value(), tol);
  EXPECT_NEAR(kGot.Y().Value(), kExpected.Y().Value(), tol);
  EXPECT_NEAR(kGot.Z().Value(), kExpected.Z().Value(), tol);
}

}  // namespace

TEST(WindTest, DuplicateRangeNodesUsePreviousWindWithoutDivision) {
  constexpr uint32_t kDupRangeFt = 100U;
  constexpr double kNode0X = 10.0;
  constexpr double kNode0Y = 1.0;
  constexpr double kNode0Z = 2.0;
  constexpr double kNode1X = 30.0;
  constexpr double kNode1Y = 3.0;
  constexpr double kNode1Z = 4.0;
  constexpr double kProbeRangeFt = 50.0;

  LobContext ctx{};
  ctx.wind_count = 2U;
  ctx.wind_nodes[0] = {kDupRangeFt, kNode0X, kNode0Y, kNode0Z};
  ctx.wind_nodes[1] = {kDupRangeFt, kNode1X, kNode1Y, kNode1Z};
  ctx.wind_shear_exponent = 0.0;

  const lob::TrajectoryStateT kState = MakeStateAtPosition(kProbeRangeFt, 0.0);
  const lob::CartesianT<lob::FpsT> kWind = lob::GetWind(ctx, kState);
  EXPECT_DOUBLE_EQ(kWind.X().Value(), kNode0X);
  EXPECT_DOUBLE_EQ(kWind.Y().Value(), kNode0Y);
  EXPECT_DOUBLE_EQ(kWind.Z().Value(), kNode0Z);
}

TEST(WindTest, ZeroAndNonDownwardGravityFallBackToUnitCosRangeAngle) {
  constexpr double kBaseWindX = 10.0;
  constexpr double kBaseWindY = -2.0;
  constexpr double kBaseWindZ = 5.0;
  constexpr double kShearExp = 0.25;
  constexpr double kProbeHeightFt = 9.0;
  constexpr double kShearRatio = 10.0;
  constexpr double kGravityFps2 = 32.174;

  LobContext ctx{};
  ctx.wind_count = 1U;
  ctx.wind_nodes[0] = {0U, kBaseWindX, kBaseWindY, kBaseWindZ};
  ctx.wind_shear_exponent = kShearExp;

  const lob::TrajectoryStateT kState = MakeStateAtPosition(0.0, kProbeHeightFt);
  const double kExpectedFactor = std::pow(kShearRatio, kShearExp);

  ctx.gravity = {0.0, 0.0};
  const lob::CartesianT<lob::FpsT> kZeroGravWind = lob::GetWind(ctx, kState);
  EXPECT_DOUBLE_EQ(kZeroGravWind.X().Value(), kBaseWindX * kExpectedFactor);
  EXPECT_DOUBLE_EQ(kZeroGravWind.Y().Value(), kBaseWindY * kExpectedFactor);
  EXPECT_DOUBLE_EQ(kZeroGravWind.Z().Value(), kBaseWindZ * kExpectedFactor);

  ctx.gravity = {0.0, kGravityFps2};
  const lob::CartesianT<lob::FpsT> kUpwardGravWind = lob::GetWind(ctx, kState);
  EXPECT_DOUBLE_EQ(kUpwardGravWind.X().Value(), kBaseWindX * kExpectedFactor);
  EXPECT_DOUBLE_EQ(kUpwardGravWind.Y().Value(), kBaseWindY * kExpectedFactor);
  EXPECT_DOUBLE_EQ(kUpwardGravWind.Z().Value(), kBaseWindZ * kExpectedFactor);

  ctx.gravity = {kGravityFps2, 0.0};
  const lob::CartesianT<lob::FpsT> kHorizGravWind = lob::GetWind(ctx, kState);
  EXPECT_DOUBLE_EQ(kHorizGravWind.X().Value(), kBaseWindX * kExpectedFactor);
  EXPECT_DOUBLE_EQ(kHorizGravWind.Y().Value(), kBaseWindY * kExpectedFactor);
  EXPECT_DOUBLE_EQ(kHorizGravWind.Z().Value(), kBaseWindZ * kExpectedFactor);
}

TEST(WindTest, WindShearExponentPositiveZeroAndNaN) {
  constexpr double kBaseWindX = 10.0;
  constexpr double kBaseWindY = -2.0;
  constexpr double kBaseWindZ = 5.0;
  constexpr uint32_t kNode1RangeFt = 1000U;
  constexpr double kNode1WindX = 20.0;
  constexpr double kNode1WindY = -4.0;
  constexpr double kNode1WindZ = 10.0;
  constexpr double kShearExp = 0.25;
  constexpr double kProbeHeightFt = 9.0;
  constexpr double kShearRatio = 10.0;
  constexpr double kGravityFps2 = -32.174;

  const lob::TrajectoryStateT kState = MakeStateAtPosition(0.0, kProbeHeightFt);
  const double kExpectedFactor = std::pow(kShearRatio, kShearExp);
  const double kNaN = std::numeric_limits<double>::quiet_NaN();

  LobContext ctx{};
  ctx.wind_count = 2U;
  ctx.wind_nodes[0] = {0U, kBaseWindX, kBaseWindY, kBaseWindZ};
  ctx.wind_nodes[1] = {kNode1RangeFt, kNode1WindX, kNode1WindY, kNode1WindZ};
  ctx.gravity = {0.0, kGravityFps2};

  ctx.wind_shear_exponent = kShearExp;
  const lob::CartesianT<lob::FpsT> kPositive = lob::GetWind(ctx, kState);
  EXPECT_DOUBLE_EQ(kPositive.X().Value(), kBaseWindX * kExpectedFactor);
  EXPECT_DOUBLE_EQ(kPositive.Y().Value(), kBaseWindY * kExpectedFactor);
  EXPECT_DOUBLE_EQ(kPositive.Z().Value(), kBaseWindZ * kExpectedFactor);

  ctx.wind_shear_exponent = 0.0;
  const lob::CartesianT<lob::FpsT> kZero = lob::GetWind(ctx, kState);
  EXPECT_DOUBLE_EQ(kZero.X().Value(), kBaseWindX);
  EXPECT_DOUBLE_EQ(kZero.Y().Value(), kBaseWindY);
  EXPECT_DOUBLE_EQ(kZero.Z().Value(), kBaseWindZ);

  ctx.wind_shear_exponent = kNaN;
  const lob::CartesianT<lob::FpsT> kNanMulti = lob::GetWind(ctx, kState);
  EXPECT_DOUBLE_EQ(kNanMulti.X().Value(), kBaseWindX);
  EXPECT_DOUBLE_EQ(kNanMulti.Y().Value(), kBaseWindY);
  EXPECT_DOUBLE_EQ(kNanMulti.Z().Value(), kBaseWindZ);

  ctx.wind_count = 1U;
  const lob::CartesianT<lob::FpsT> kNanSingle = lob::GetWind(ctx, kState);
  EXPECT_DOUBLE_EQ(kNanSingle.X().Value(), kBaseWindX);
  EXPECT_DOUBLE_EQ(kNanSingle.Y().Value(), kBaseWindY);
  EXPECT_DOUBLE_EQ(kNanSingle.Z().Value(), kBaseWindZ);
}

TEST(WindTest, WindSamplerPowerLawMatchesGetWindWithinTightTolerance) {
  constexpr double kBaseWindX = 12.0;
  constexpr double kBaseWindY = -1.5;
  constexpr double kBaseWindZ = 8.0;
  constexpr double kGravX = -5.0;
  constexpr double kGravY = -31.78;
  constexpr double kRelTol = 1.0e-5;
  constexpr std::array<double, 6> kExponents = {0.05, 0.143, 0.25,
                                                0.5,  0.75,  1.0};
  constexpr std::array<double, 9> kHeights = {-5.0, 0.0,   1.0,   1.7,  12.3,
                                              47.8, 128.0, 299.5, 450.0};

  LobContext ctx{};
  ctx.wind_count = 1U;
  ctx.wind_nodes[0] = {0U, kBaseWindX, kBaseWindY, kBaseWindZ};
  ctx.gravity = {kGravX, kGravY};

  for (const double kAlpha : kExponents) {
    ctx.wind_shear_exponent = kAlpha;
    lob::WindSampler sampler(ctx);
    for (const double kY : kHeights) {
      ExpectSamplerNearGetWind(ctx, &sampler, 0.0, kY, kRelTol);
    }
  }
}

TEST(WindTest, WindSamplerEmptyAndCursorSeekMatchGetWind) {
  constexpr uint32_t kR0 = 0U;
  constexpr uint32_t kR1 = 300U;
  constexpr uint32_t kR2 = 300U;
  constexpr uint32_t kR3 = 900U;
  constexpr double kW0 = 4.0;
  constexpr double kW1 = 8.0;
  constexpr double kW2 = 30.0;
  constexpr double kW3 = 20.0;
  constexpr double kGravityFps2 = -32.174;
  constexpr double kExactTol = 1.0e-12;

  LobContext empty_ctx{};
  empty_ctx.wind_count = 0U;
  ExpectSamplerMatchesGetWindAt(empty_ctx, 0.0, 0.0, kExactTol);

  LobContext ctx{};
  ctx.wind_count = 4U;
  ctx.wind_nodes[0] = {kR0, kW0, 0.0, kW0};
  ctx.wind_nodes[1] = {kR1, kW1, 0.0, kW1};
  ctx.wind_nodes[2] = {kR2, kW2, 0.0, kW2};
  ctx.wind_nodes[3] = {kR3, kW3, 0.0, kW3};
  ctx.gravity = {0.0, kGravityFps2};

  lob::WindSampler sampler(ctx);
  constexpr std::array<double, 8> kSequenceFt = {-10.0,  150.0, 600.0, 300.0,
                                                 1200.0, 450.0, 100.0, 0.0};
  for (const double kX : kSequenceFt) {
    ExpectSamplerNearGetWind(ctx, &sampler, kX, 0.0, kExactTol);
  }

  LobContext trailing_dup_ctx{};
  trailing_dup_ctx.wind_count = 3U;
  trailing_dup_ctx.wind_nodes[0] = {kR0, kW0, 0.0, kW0};
  trailing_dup_ctx.wind_nodes[1] = {kR1, kW1, 0.0, kW1};
  trailing_dup_ctx.wind_nodes[2] = {kR2, kW2, 0.0, kW2};
  trailing_dup_ctx.gravity = {0.0, kGravityFps2};

  lob::WindSampler trailing_sampler(trailing_dup_ctx);
  constexpr double kAtDupRangeFt = 300.0;
  constexpr double kBeyondDupRangeFt = 400.0;
  ExpectSamplerNearGetWind(trailing_dup_ctx, &trailing_sampler, kAtDupRangeFt,
                           0.0, kExactTol);
  ExpectSamplerNearGetWind(trailing_dup_ctx, &trailing_sampler,
                           kBeyondDupRangeFt, 0.0, kExactTol);
}

TEST(WindTest, WindSamplerNonDownwardGravityFallBacksMatchGetWind) {
  constexpr double kWindX = 6.0;
  constexpr double kWindZ = 9.0;
  constexpr double kGravityFps2 = 32.174;
  constexpr double kShearExp = 0.25;
  constexpr double kRelTol = 1.0e-5;

  LobContext ctx{};
  ctx.wind_count = 1U;
  ctx.wind_nodes[0] = {0U, kWindX, 0.0, kWindZ};
  ctx.wind_shear_exponent = kShearExp;

  ctx.gravity = {0.0, 0.0};
  ExpectSamplerMatchesGetWindAt(ctx, 0.0, 0.0, kRelTol);

  ctx.gravity = {0.0, kGravityFps2};
  ExpectSamplerMatchesGetWindAt(ctx, 0.0, 0.0, kRelTol);
}

}  // namespace tests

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
