// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

#include "wind.hpp"

#include <gtest/gtest.h>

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
