// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

#include "wind.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <limits>

#include "cartesian.hpp"
#include "eng_units.hpp"
#include "lob/lob.h"
#include "ode.hpp"

namespace tests {

namespace {

lob::TrajectoryStateT MakeStateAtPosition(double x_ft, double y_ft) {
  return lob::TrajectoryStateT(
      lob::CartesianT<lob::FeetT>(lob::FeetT(x_ft), lob::FeetT(y_ft),
                                  lob::FeetT(0.0)),
      lob::CartesianT<lob::FpsT>(lob::FpsT(0.0), lob::FpsT(0.0),
                                 lob::FpsT(0.0)));
}

}  // namespace

TEST(WindTest, DuplicateRangeNodesUsePreviousWindWithoutDivision) {
  LobContext ctx{};
  ctx.wind_count = 2U;
  ctx.wind_nodes[0] = {100U, 10.0, 1.0, 2.0};
  ctx.wind_nodes[1] = {100U, 30.0, 3.0, 4.0};
  ctx.wind_shear_exponent = 0.0;

  const lob::TrajectoryStateT kState = MakeStateAtPosition(50.0, 0.0);
  const lob::CartesianT<lob::FpsT> kWind = lob::GetWind(ctx, kState);
  EXPECT_DOUBLE_EQ(kWind.X().Value(), 10.0);
  EXPECT_DOUBLE_EQ(kWind.Y().Value(), 1.0);
  EXPECT_DOUBLE_EQ(kWind.Z().Value(), 2.0);
}

TEST(WindTest, ZeroAndNonDownwardGravityFallBackToUnitCosRangeAngle) {
  LobContext ctx{};
  ctx.wind_count = 1U;
  ctx.wind_nodes[0] = {0U, 10.0, -2.0, 5.0};
  ctx.wind_shear_exponent = 0.25;

  const lob::TrajectoryStateT kState = MakeStateAtPosition(0.0, 9.0);
  const double kExpectedFactor = std::pow(10.0, 0.25);

  ctx.gravity = {0.0, 0.0};
  const lob::CartesianT<lob::FpsT> kZeroGravWind = lob::GetWind(ctx, kState);
  EXPECT_DOUBLE_EQ(kZeroGravWind.X().Value(), 10.0 * kExpectedFactor);
  EXPECT_DOUBLE_EQ(kZeroGravWind.Y().Value(), -2.0 * kExpectedFactor);
  EXPECT_DOUBLE_EQ(kZeroGravWind.Z().Value(), 5.0 * kExpectedFactor);

  ctx.gravity = {0.0, 32.174};
  const lob::CartesianT<lob::FpsT> kUpwardGravWind = lob::GetWind(ctx, kState);
  EXPECT_DOUBLE_EQ(kUpwardGravWind.X().Value(), 10.0 * kExpectedFactor);
  EXPECT_DOUBLE_EQ(kUpwardGravWind.Y().Value(), -2.0 * kExpectedFactor);
  EXPECT_DOUBLE_EQ(kUpwardGravWind.Z().Value(), 5.0 * kExpectedFactor);

  ctx.gravity = {32.174, 0.0};
  const lob::CartesianT<lob::FpsT> kHorizGravWind = lob::GetWind(ctx, kState);
  EXPECT_DOUBLE_EQ(kHorizGravWind.X().Value(), 10.0 * kExpectedFactor);
  EXPECT_DOUBLE_EQ(kHorizGravWind.Y().Value(), -2.0 * kExpectedFactor);
  EXPECT_DOUBLE_EQ(kHorizGravWind.Z().Value(), 5.0 * kExpectedFactor);
}

TEST(WindTest, WindShearExponentPositiveZeroAndNaN) {
  const lob::TrajectoryStateT kState = MakeStateAtPosition(0.0, 9.0);
  const double kExpectedFactor = std::pow(10.0, 0.25);
  const double kNaN = std::numeric_limits<double>::quiet_NaN();

  LobContext ctx{};
  ctx.wind_count = 2U;
  ctx.wind_nodes[0] = {0U, 10.0, -2.0, 5.0};
  ctx.wind_nodes[1] = {1000U, 20.0, -4.0, 10.0};
  ctx.gravity = {0.0, -32.174};

  ctx.wind_shear_exponent = 0.25;
  const lob::CartesianT<lob::FpsT> kPositive = lob::GetWind(ctx, kState);
  EXPECT_DOUBLE_EQ(kPositive.X().Value(), 10.0 * kExpectedFactor);
  EXPECT_DOUBLE_EQ(kPositive.Y().Value(), -2.0 * kExpectedFactor);
  EXPECT_DOUBLE_EQ(kPositive.Z().Value(), 5.0 * kExpectedFactor);

  ctx.wind_shear_exponent = 0.0;
  const lob::CartesianT<lob::FpsT> kZero = lob::GetWind(ctx, kState);
  EXPECT_DOUBLE_EQ(kZero.X().Value(), 10.0);
  EXPECT_DOUBLE_EQ(kZero.Y().Value(), -2.0);
  EXPECT_DOUBLE_EQ(kZero.Z().Value(), 5.0);

  ctx.wind_shear_exponent = kNaN;
  const lob::CartesianT<lob::FpsT> kNanMulti = lob::GetWind(ctx, kState);
  EXPECT_DOUBLE_EQ(kNanMulti.X().Value(), 10.0);
  EXPECT_DOUBLE_EQ(kNanMulti.Y().Value(), -2.0);
  EXPECT_DOUBLE_EQ(kNanMulti.Z().Value(), 5.0);

  ctx.wind_count = 1U;
  const lob::CartesianT<lob::FpsT> kNanSingle = lob::GetWind(ctx, kState);
  EXPECT_DOUBLE_EQ(kNanSingle.X().Value(), 10.0);
  EXPECT_DOUBLE_EQ(kNanSingle.Y().Value(), -2.0);
  EXPECT_DOUBLE_EQ(kNanSingle.Z().Value(), 5.0);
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
