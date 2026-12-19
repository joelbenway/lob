// Copyright (c) 2025  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

#include "solve_angle.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>

#include "cartesian.hpp"
#include "constants.hpp"
#include "eng_units.hpp"
#include "helpers.hpp"
#include "lob/lob.h"
#include "lob/lob.hpp"
#include "ode.hpp"
#include "solve_step.hpp"
#include "splines.hpp"

namespace tests {
namespace {

struct SolveAngleELRTest : public testing::Test {
  const double kTestBC = 0.436;
  const uint16_t kTestMuzzleVelocity = 3100U;
  const double kTestZeroAngle = 6.11;

  LobContext BuildContext(double bc, uint16_t mv) const {
    LobBuilder builder{};
    LobBuilderInit(&builder);
    LobBuilderBallisticCoefficientPsi(&builder, bc);
    LobBuilderInitialVelocityFps(&builder, mv);
    LobBuilderZeroAngleMOA(&builder, kTestZeroAngle);
    LobContext result{};
    LobBuilderBuild(&builder, &result);
    EXPECT_EQ(result.error, kLobErrorNone);
    LobBuilderDestroy(&builder);
    return result;
  }

  LobContext ctx{};

  void SetUp() override { ctx = BuildContext(kTestBC, kTestMuzzleVelocity); }
};

TEST_F(SolveAngleELRTest, FastInverseAngleZeroResidualReturnsInputAngle) {
  const lob::RadiansT kTheta(0.1);
  const lob::FeetT kResidual(0.0);
  const lob::FeetT kRange(300.0);
  const lob::RadiansT kResult =
      lob::FastInverseAngle(kTheta, kResidual, kRange);
  EXPECT_DOUBLE_EQ(kResult.Value(), kTheta.Value());
}

TEST_F(SolveAngleELRTest, FastInverseAngleNonPositiveRangeReturnsInputAngle) {
  const lob::RadiansT kTheta(0.1);
  const lob::FeetT kResidual(3.0);
  for (const double kRangeValue : {0.0, -300.0}) {
    const lob::FeetT kRange(kRangeValue);
    const lob::RadiansT kResult =
        lob::FastInverseAngle(kTheta, kResidual, kRange);
    EXPECT_DOUBLE_EQ(kResult.Value(), kTheta.Value());
  }
}

TEST_F(SolveAngleELRTest, FastInverseAngleNegativeResidualIncreasesAngle) {
  const lob::RadiansT kTheta(0.1);
  const lob::FeetT kRange(300.0);
  const lob::RadiansT kResultPos =
      lob::FastInverseAngle(kTheta, lob::FeetT(3.0), kRange);
  const lob::RadiansT kResultNeg =
      lob::FastInverseAngle(kTheta, lob::FeetT(-3.0), kRange);
  EXPECT_LT(kResultPos.Value(), kTheta.Value());
  EXPECT_GT(kResultNeg.Value(), kTheta.Value());
}

TEST_F(SolveAngleELRTest, FastInverseAngleMonotonicInResidual) {
  const lob::RadiansT kTheta(0.1);
  const lob::FeetT kRange(300.0);
  const lob::RadiansT kR1 =
      lob::FastInverseAngle(kTheta, lob::FeetT(1.0), kRange);
  const lob::RadiansT kR2 =
      lob::FastInverseAngle(kTheta, lob::FeetT(2.0), kRange);
  const lob::RadiansT kR3 =
      lob::FastInverseAngle(kTheta, lob::FeetT(3.0), kRange);
  EXPECT_GT(kR1.Value(), kR2.Value());
  EXPECT_GT(kR2.Value(), kR3.Value());
}

lob::FeetT FireAndMeasureImpact(const LobContext& ctx,
                                const lob::MoaT& launch_angle,
                                const lob::FeetT& range) {
  return lob::detail::FireToTarget(ctx, range, lob::FeetT(0.0),
                                   lob::RadiansT(launch_angle),
                                   lob::DensityMode::kFixed);
}

TEST_F(SolveAngleELRTest, SolveAngleELRConvergesFromZeroSeed) {
  const lob::FeetT kRange = lob::FeetT(lob::YardT(300));
  const lob::MoaT kAngle =
      lob::SolveAngle(ctx, kRange, lob::FeetT(0.0), lob::RadiansT(0.0));
  ASSERT_FALSE(kAngle.IsNaN());
  EXPECT_TRUE(std::isfinite(kAngle.Value()));
  EXPECT_GT(kAngle.Value(), 0.0);
  EXPECT_NEAR(FireAndMeasureImpact(ctx, kAngle, kRange).Value(), 0.0, 0.1);
}

TEST_F(SolveAngleELRTest, SolveAngleELRConvergesFromPositiveSeed) {
  const lob::FeetT kRange = lob::FeetT(lob::YardT(300));
  const lob::MoaT kAngle = lob::SolveAngle(ctx, kRange, lob::FeetT(0.0),
                                           lob::RadiansT(lob::DegreesT(30)));
  ASSERT_FALSE(kAngle.IsNaN());
  EXPECT_TRUE(std::isfinite(kAngle.Value()));
  EXPECT_GT(kAngle.Value(), 0.0);
  EXPECT_NEAR(FireAndMeasureImpact(ctx, kAngle, kRange).Value(), 0.0, 0.1);
}

TEST_F(SolveAngleELRTest, SolveAngleELRConvergesFromNegativeSeed) {
  const lob::FeetT kRange = lob::FeetT(lob::YardT(300));
  const lob::MoaT kAngle = lob::SolveAngle(ctx, kRange, lob::FeetT(0.0),
                                           lob::RadiansT(lob::DegreesT(-30)));
  ASSERT_FALSE(kAngle.IsNaN());
  EXPECT_TRUE(std::isfinite(kAngle.Value()));
  EXPECT_GT(kAngle.Value(), 0.0);
  EXPECT_NEAR(FireAndMeasureImpact(ctx, kAngle, kRange).Value(), 0.0, 0.1);
}

TEST_F(SolveAngleELRTest, SolveAngleELRConvergesFromNearMaxAngleSeed) {
  const lob::FeetT kRange = lob::FeetT(lob::YardT(300));
  const lob::MoaT kAngle = lob::SolveAngle(ctx, kRange, lob::FeetT(0.0),
                                           lob::RadiansT(lob::DegreesT(44)));
  ASSERT_FALSE(kAngle.IsNaN());
  EXPECT_TRUE(std::isfinite(kAngle.Value()));
  EXPECT_GT(kAngle.Value(), 0.0);
  EXPECT_NEAR(FireAndMeasureImpact(ctx, kAngle, kRange).Value(), 0.0, 0.1);
}

TEST_F(SolveAngleELRTest, SolveAngleELRRoundTripImpactHeightZero) {
  const lob::FeetT kRange = lob::FeetT(lob::YardT(300));
  const lob::MoaT kLaunchAngle =
      lob::SolveAngle(ctx, kRange, lob::FeetT(0.0), lob::RadiansT(0.0));
  ASSERT_FALSE(kLaunchAngle.IsNaN());
  EXPECT_NEAR(FireAndMeasureImpact(ctx, kLaunchAngle, kRange).Value(), 0.0,
              0.1);
}

TEST_F(SolveAngleELRTest, SolveAngleELRRoundTripImpactHeightPositive) {
  const lob::FeetT kRange = lob::FeetT(lob::YardT(300));
  const lob::FeetT kImpactHeight(3.0);
  const lob::MoaT kLaunchAngle =
      lob::SolveAngle(ctx, kRange, kImpactHeight, lob::RadiansT(0.0));
  ASSERT_FALSE(kLaunchAngle.IsNaN());
  EXPECT_NEAR(FireAndMeasureImpact(ctx, kLaunchAngle, kRange).Value(),
              kImpactHeight.Value(), 0.1);
}

TEST_F(SolveAngleELRTest, SolveAngleELRRoundTripImpactHeightNegative) {
  const lob::FeetT kRange = lob::FeetT(lob::YardT(300));
  const lob::FeetT kImpactHeight(-3.0);
  const lob::MoaT kLaunchAngle =
      lob::SolveAngle(ctx, kRange, kImpactHeight, lob::RadiansT(0.0));
  ASSERT_FALSE(kLaunchAngle.IsNaN());
  EXPECT_NEAR(FireAndMeasureImpact(ctx, kLaunchAngle, kRange).Value(),
              kImpactHeight.Value(), 0.1);
}

TEST_F(SolveAngleELRTest, SolveAngleELRVeryShortRange) {
  const lob::FeetT kRange(10.0);
  const lob::MoaT kAngle =
      lob::SolveAngle(ctx, kRange, lob::FeetT(0.0), lob::RadiansT(0.0));
  EXPECT_FALSE(kAngle.IsNaN());
}

TEST_F(SolveAngleELRTest, SolveAngleELRTightTolerance) {
  const lob::FeetT kRange = lob::FeetT(lob::YardT(300));
  const lob::RadiansT kTol = lob::RadiansT(lob::MoaT(0.001));
  const lob::MoaT kAngle =
      lob::SolveAngle(ctx, kRange, lob::FeetT(0.0), lob::RadiansT(0.0), kTol);
  ASSERT_FALSE(kAngle.IsNaN());
  EXPECT_TRUE(std::isfinite(kAngle.Value()));
  EXPECT_NEAR(FireAndMeasureImpact(ctx, kAngle, kRange).Value(), 0.0, 0.01);
}

TEST_F(SolveAngleELRTest, SolveAngleELRUnreachableTargetReturnsNaN) {
  const LobContext kWeakCtx = BuildContext(0.1, 600U);
  const lob::FeetT kRange = lob::FeetT(lob::YardT(2000));
  const lob::MoaT kAngle =
      lob::SolveAngle(kWeakCtx, kRange, lob::FeetT(0.0), lob::RadiansT(0.0));
  EXPECT_TRUE(kAngle.IsNaN());
}

TEST_F(SolveAngleELRTest, SolveAngleELRAngleClampPastMaxAngleReturnsNaN) {
  const lob::FeetT kRange(10.0);
  const lob::MoaT kAngle = lob::SolveAngle(ctx, kRange, lob::FeetT(15.0),
                                           lob::RadiansT(lob::DegreesT(44)));
  EXPECT_TRUE(kAngle.IsNaN());
}

TEST_F(SolveAngleELRTest, SolveInverseELRMatchesSolveAngleELR) {
  const std::array<uint32_t, 3> kRanges = {900U, 1800U, 3000U};
  const double kToleranceMoa = 0.01;
  for (const uint32_t kRangeFt : kRanges) {
    LobOutput inverse{};
    ASSERT_EQ(LobSolveInverseELR(&ctx, &kRangeFt, &inverse, 1U), 1U);
    const lob::MoaT kSolved = lob::SolveAngleELR(
        ctx, lob::FeetT(static_cast<double>(kRangeFt)), lob::FeetT(0.0),
        lob::RadiansT(lob::MoaT(ctx.zero_angle)));
    ASSERT_FALSE(kSolved.IsNaN());
    EXPECT_NEAR(kSolved.Value(), kTestZeroAngle + inverse.elevation,
                kToleranceMoa)
        << "range=" << kRangeFt;
  }
}

TEST_F(SolveAngleELRTest, SolveInverseMatchesSolveAngleELR) {
  const std::array<uint32_t, 3> kRanges = {900U, 1800U, 3000U};
  const double kToleranceMoa = 0.01;
  for (const uint32_t kRangeFt : kRanges) {
    LobOutput inverse{};
    ASSERT_EQ(LobSolveInverse(&ctx, &kRangeFt, &inverse, 1U), 1U);
    const lob::MoaT kSolved = lob::SolveAngle(
        ctx, lob::FeetT(static_cast<double>(kRangeFt)), lob::FeetT(0.0),
        lob::RadiansT(lob::MoaT(ctx.zero_angle)));
    ASSERT_FALSE(kSolved.IsNaN());
    EXPECT_NEAR(kSolved.Value(), kTestZeroAngle + inverse.elevation,
                kToleranceMoa)
        << "range=" << kRangeFt;
  }
}

TEST(BuilderZeroAngleTest, MatchesSolveAngleELR) {
  const double kTestBC = 0.436;
  const uint16_t kTestMuzzleVelocity = 3100U;
  const double kZeroDistanceYards = 100.0;

  LobBuilder builder{};
  LobBuilderInit(&builder);
  LobBuilderBallisticCoefficientPsi(&builder, kTestBC);
  LobBuilderInitialVelocityFps(&builder, kTestMuzzleVelocity);
  LobBuilderZeroDistanceYds(&builder, kZeroDistanceYards);
  LobContext ctx{};
  LobBuilderBuild(&builder, &ctx);
  ASSERT_EQ(ctx.error, kLobErrorNone);
  LobBuilderDestroy(&builder);

  const lob::FeetT kRange = lob::FeetT(lob::YardT(kZeroDistanceYards));
  const auto kSeed = std::max(
      lob::constant::kMinAngle,
      std::min(
          lob::constant::kMaxAngle,
          lob::RadiansT(0.5 * lob::kStandardGravityFtPerSecSq * kRange.Value() /
                        (kTestMuzzleVelocity * kTestMuzzleVelocity))));
  const lob::MoaT kAngle = lob::SolveAngle(ctx, kRange, lob::FeetT(0.0), kSeed);
  ASSERT_FALSE(kAngle.IsNaN());
  EXPECT_NEAR(kAngle.Value(), ctx.zero_angle, 1.0e-6);
}

TEST(SolveAngleTest, AzimuthConvergenceWithOffset) {
  constexpr double kDiameter = 0.224;
  constexpr double kMassGrains = 77.0;
  constexpr uint16_t kMuzzleVelocityFps = 2750;
  constexpr double kBcPsi = 0.372;
  constexpr double kZeroDistanceYds = 100.0;
  constexpr double kOpticHeightInches = 1.5;
  constexpr double kOpticOffsetInches = 1.5;
  constexpr double kExpectedAzimuthMoa = -1.432;
  constexpr double kTol = 0.05;

  lob::Builder builder;
  builder.DiameterInch(kDiameter)
      .MassGrains(kMassGrains)
      .InitialVelocityFps(kMuzzleVelocityFps)
      .BallisticCoefficientPsi(kBcPsi)
      .ZeroDistanceYds(kZeroDistanceYds)
      .OpticHeightInches(kOpticHeightInches)
      .OpticLateralOffsetInches(kOpticOffsetInches);
  const lob::Context kCtx = builder.Build();

  ASSERT_EQ(kCtx.error, lob::ErrorT::kNone);
  EXPECT_LT(kCtx.zero_azimuth, 0.0);
  EXPECT_NEAR(kCtx.zero_azimuth, kExpectedAzimuthMoa, kTol);
}

TEST(SolveAngleTest, AzimuthZeroWhenNoLateralForcesAndNoOffset) {
  constexpr double kDiameter = 0.224;
  constexpr double kMassGrains = 77.0;
  constexpr uint16_t kMuzzleVelocityFps = 2750;
  constexpr double kBcPsi = 0.372;
  constexpr double kZeroDistanceYds = 100.0;
  constexpr double kOpticHeightInches = 1.5;
  constexpr double kOpticOffsetInches = 0.0;

  lob::Builder builder;
  builder.DiameterInch(kDiameter)
      .MassGrains(kMassGrains)
      .InitialVelocityFps(kMuzzleVelocityFps)
      .BallisticCoefficientPsi(kBcPsi)
      .ZeroDistanceYds(kZeroDistanceYds)
      .OpticHeightInches(kOpticHeightInches)
      .OpticLateralOffsetInches(kOpticOffsetInches);
  const lob::Context kCtx = builder.Build();

  ASSERT_EQ(kCtx.error, lob::ErrorT::kNone);
  EXPECT_DOUBLE_EQ(kCtx.zero_azimuth, 0.0);
}

TEST(SolveAngleTest, AzimuthAbsorbsCrosswindAtZero) {
  constexpr double kDiameter = 0.224;
  constexpr double kMassGrains = 77.0;
  constexpr uint16_t kMuzzleVelocityFps = 2750;
  constexpr double kBcPsi = 0.372;
  constexpr double kZeroDistanceYds = 100.0;
  constexpr double kWindSpeedMph = 10.0;
  constexpr double kWindHeadingDeg = 90.0;

  lob::Builder builder;
  builder.DiameterInch(kDiameter)
      .MassGrains(kMassGrains)
      .InitialVelocityFps(kMuzzleVelocityFps)
      .BallisticCoefficientPsi(kBcPsi)
      .ZeroDistanceYds(kZeroDistanceYds)
      .WindSpeedMph(kWindSpeedMph)
      .WindHeadingDeg(kWindHeadingDeg);
  const lob::Context kCtx = builder.Build();

  ASSERT_EQ(kCtx.error, lob::ErrorT::kNone);
  EXPECT_LT(kCtx.zero_azimuth, 0.0);
}

TEST(SolveAngleTest, SolveAngleDefaultSeedMatchesExplicitAerodynamicSeed) {
  const double kTestBC = 0.436;
  const uint16_t kTestMuzzleVelocity = 3100U;
  const double kZeroDistanceYards = 200.0;

  LobBuilder builder{};
  LobBuilderInit(&builder);
  LobBuilderBallisticCoefficientPsi(&builder, kTestBC);
  LobBuilderInitialVelocityFps(&builder, kTestMuzzleVelocity);
  LobBuilderZeroDistanceYds(&builder, kZeroDistanceYards);
  LobContext ctx{};
  LobBuilderBuild(&builder, &ctx);
  ASSERT_EQ(ctx.error, kLobErrorNone);
  LobBuilderDestroy(&builder);

  const lob::FeetT kRange = lob::FeetT(lob::YardT(kZeroDistanceYards));
  const auto kExplicitSeed =
      lob::EstimateAerodynamicSeed(ctx, kRange, lob::FeetT(0.0));
  const lob::MoaT kAngleExplicit =
      lob::SolveAngle(ctx, kRange, lob::FeetT(0.0), kExplicitSeed);
  const lob::MoaT kAngleDefault = lob::SolveAngle(ctx, kRange);

  ASSERT_FALSE(kAngleExplicit.IsNaN());
  ASSERT_FALSE(kAngleDefault.IsNaN());
  EXPECT_DOUBLE_EQ(kAngleExplicit.Value(), kAngleDefault.Value());
  EXPECT_NEAR(kAngleDefault.Value(), ctx.zero_angle, 1.0e-6);
}

TEST(SolveAngleTest, SolveAngleAzimuthDefaultSeedMatchesExplicitAzimuthSeed) {
  const double kTestBC = 0.436;
  const uint16_t kTestMuzzleVelocity = 3100U;
  const double kZeroDistanceYards = 100.0;
  constexpr double kOpticOffsetInches = 1.5;
  constexpr double kWindSpeedMph = 10.0;
  constexpr double kWindHeadingDeg = 90.0;

  LobBuilder builder{};
  LobBuilderInit(&builder);
  LobBuilderBallisticCoefficientPsi(&builder, kTestBC);
  LobBuilderInitialVelocityFps(&builder, kTestMuzzleVelocity);
  LobBuilderZeroDistanceYds(&builder, kZeroDistanceYards);
  LobBuilderOpticLateralOffsetInches(&builder, kOpticOffsetInches);
  LobBuilderWindSpeedMph(&builder, kWindSpeedMph);
  LobBuilderWindHeadingDeg(&builder, kWindHeadingDeg);
  LobContext ctx{};
  LobBuilderBuild(&builder, &ctx);
  ASSERT_EQ(ctx.error, kLobErrorNone);
  LobBuilderDestroy(&builder);

  const lob::FeetT kRange = lob::FeetT(lob::YardT(kZeroDistanceYards));
  const auto kExplicitSeed = lob::EstimateAzimuthSeed(ctx, kRange);
  const lob::MoaT kAzExplicit =
      lob::SolveAngleAzimuth(ctx, kRange, kExplicitSeed);
  const lob::MoaT kAzDefault = lob::SolveAngleAzimuth(ctx, kRange);

  ASSERT_FALSE(kAzExplicit.IsNaN());
  ASSERT_FALSE(kAzDefault.IsNaN());
  EXPECT_DOUBLE_EQ(kAzExplicit.Value(), kAzDefault.Value());
  EXPECT_NEAR(kAzDefault.Value(), ctx.zero_azimuth, 1.0e-6);
}

TEST(SolveAngleTest, EstimateDragPerDistanceInvalidInputsReturnZero) {
  constexpr double kTestVelocityFps = 3000.0;
  constexpr double kTestSpeedOfSoundFps = 1116.45;
  LobContext ctx{};
  ctx.speed_of_sound = 0.0;
  EXPECT_DOUBLE_EQ(lob::EstimateDragPerDistance(ctx, kTestVelocityFps), 0.0);
  ctx.speed_of_sound = kTestSpeedOfSoundFps;
  ctx.drag_coeff = 0.0;
  EXPECT_DOUBLE_EQ(lob::EstimateDragPerDistance(ctx, kTestVelocityFps), 0.0);
}

TEST(SolveAngleTest, EstimateAerodynamicSeedInvalidInputsReturnZero) {
  constexpr uint16_t kTestVelocityFps = 3000U;
  constexpr lob::FeetT kRangeNeg(-10.0);
  constexpr lob::FeetT kRangePos(300.0);
  LobContext ctx{};
  ctx.velocity = kTestVelocityFps;
  EXPECT_DOUBLE_EQ(
      lob::EstimateAerodynamicSeed(ctx, lob::FeetT(0.0), lob::FeetT(0.0))
          .Value(),
      0.0);
  EXPECT_DOUBLE_EQ(
      lob::EstimateAerodynamicSeed(ctx, kRangeNeg, lob::FeetT(0.0)).Value(),
      0.0);
  EXPECT_DOUBLE_EQ(lob::EstimateAerodynamicSeed(
                       ctx, lob::FeetT(lob::NaN<double>()), lob::FeetT(0.0))
                       .Value(),
                   0.0);
  ctx.velocity = 0.0;
  EXPECT_DOUBLE_EQ(
      lob::EstimateAerodynamicSeed(ctx, kRangePos, lob::FeetT(0.0)).Value(),
      0.0);
  ctx.velocity = lob::NaN<double>();
  EXPECT_DOUBLE_EQ(
      lob::EstimateAerodynamicSeed(ctx, kRangePos, lob::FeetT(0.0)).Value(),
      0.0);
  ctx.velocity = kTestVelocityFps;
  ctx.aerodynamic_jump = std::numeric_limits<double>::infinity();
  EXPECT_DOUBLE_EQ(
      lob::EstimateAerodynamicSeed(ctx, kRangePos, lob::FeetT(0.0)).Value(),
      0.0);
}

TEST(SolveAngleTest, EstimateAzimuthSeedInvalidInputsReturnZero) {
  constexpr lob::FeetT kRangeNeg(-100.0);
  const LobContext kCtx{};
  EXPECT_DOUBLE_EQ(lob::EstimateAzimuthSeed(kCtx, lob::FeetT(0.0)).Value(),
                   0.0);
  EXPECT_DOUBLE_EQ(lob::EstimateAzimuthSeed(kCtx, kRangeNeg).Value(), 0.0);
  EXPECT_DOUBLE_EQ(
      lob::EstimateAzimuthSeed(kCtx, lob::FeetT(lob::NaN<double>())).Value(),
      0.0);
}

TEST_F(SolveAngleELRTest, FireToTargetAzimuthTerminalReturnsNaN) {
  constexpr uint16_t kTerminalMinimumSpeed = 50000U;
  constexpr lob::FeetT kTargetRange(300.0);
  ctx.minimum_speed = kTerminalMinimumSpeed;
  const auto kResidual = lob::detail::FireToTargetAzimuth(
      ctx, kTargetRange, lob::RadiansT(0.0), lob::SolveStep);
  EXPECT_TRUE(kResidual.IsNaN());
  const auto kDensityResidual = lob::detail::FireToTargetAzimuth(
      ctx, kTargetRange, lob::RadiansT(0.0), lob::DensityMode::kFixed);
  EXPECT_TRUE(kDensityResidual.IsNaN());
}

TEST_F(SolveAngleELRTest, FireToTargetCoarseStepStallResolvesOnlyBeforeStop) {
  constexpr double kLowBc = 0.05;
  constexpr uint16_t kLowVelocityFps = 60U;
  constexpr double kSteepUphillDeg = 80.0;
  constexpr double kHeadwindMph = 100.0;
  constexpr double kHeadwindDeg = 180.0;
  constexpr uint16_t kCoarseStepIn = 7200U;
  constexpr uint16_t kFineStepIn = 12U;
  constexpr lob::FeetT kReachableRange(10.0);
  constexpr lob::FeetT kPastStopRange(90.0);
  constexpr double kResidualTolFt = 1e-3;
  LobBuilder builder{};
  LobBuilderInit(&builder);
  LobBuilderBallisticCoefficientPsi(&builder, kLowBc);
  LobBuilderInitialVelocityFps(&builder, kLowVelocityFps);
  LobBuilderZeroAngleMOA(&builder, 0.0);
  LobBuilderRangeAngleDeg(&builder, kSteepUphillDeg);
  LobBuilderWindSpeedMph(&builder, kHeadwindMph);
  LobBuilderWindHeadingDeg(&builder, kHeadwindDeg);
  LobBuilderStepSize(&builder, kCoarseStepIn);
  LobContext stall_ctx{};
  LobBuilderBuild(&builder, &stall_ctx);
  ASSERT_EQ(stall_ctx.error, kLobErrorNone);
  LobBuilderStepSize(&builder, kFineStepIn);
  LobContext fine_ctx{};
  LobBuilderBuild(&builder, &fine_ctx);
  ASSERT_EQ(fine_ctx.error, kLobErrorNone);
  LobBuilderDestroy(&builder);
  stall_ctx.minimum_speed = 0U;
  fine_ctx.minimum_speed = 0U;

  // Target before the true stopping point inside a stalled coarse step must
  // still resolve accurately without using a zeroed endpoint derivative.
  const auto kCoarseReachable =
      lob::detail::FireToTarget(stall_ctx, kReachableRange, lob::FeetT(0.0),
                                lob::RadiansT(0.0), lob::DensityMode::kFixed);
  const auto kFineReachable =
      lob::detail::FireToTarget(fine_ctx, kReachableRange, lob::FeetT(0.0),
                                lob::RadiansT(0.0), lob::DensityMode::kFixed);
  EXPECT_FALSE(kCoarseReachable.IsNaN());
  EXPECT_NEAR(kCoarseReachable.Value(), kFineReachable.Value(), kResidualTolFt);

  // Target beyond the stopping point (still within the coarse step's X advance)
  // must stay rejected.
  const auto kFinePastStop =
      lob::detail::FireToTarget(fine_ctx, kPastStopRange, lob::FeetT(0.0),
                                lob::RadiansT(0.0), lob::DensityMode::kFixed);
  ASSERT_TRUE(kFinePastStop.IsNaN());
  const auto kPastStop =
      lob::detail::FireToTarget(stall_ctx, kPastStopRange, lob::FeetT(0.0),
                                lob::RadiansT(0.0), lob::DensityMode::kFixed);
  EXPECT_TRUE(kPastStop.IsNaN());
}

TEST_F(SolveAngleELRTest, SolveAngleAzimuthRecoversWithinStalledCoarseStep) {
  constexpr uint16_t kVelocityFps = 60U;
  constexpr double kSteepUphillDeg = 80.0;
  constexpr double kLargeMaxTimeSec = 100.0;
  constexpr uint16_t kMediumCoarseStepIn =
      804U;  // 67 ft; stalled k4 stops ~55.83 ft
  constexpr uint16_t kHugeCoarseStepIn = 7200U;  // 600 ft
  constexpr lob::FeetT kReachableBeforeStop(56.0);
  constexpr lob::FeetT kJustPastStop(58.0);
  constexpr lob::FeetT kBeyondMediumStep(90.0);
  constexpr double kAzimuthTolMoa = 1e-3;

  // Zero-drag 60 fps shot at 80 deg uphill stops at ~56.81 ft.
  LobBuilder builder{};
  LobBuilderInit(&builder);
  LobBuilderBallisticCoefficientPsi(&builder, kTestBC);
  LobBuilderInitialVelocityFps(&builder, kVelocityFps);
  LobBuilderZeroAngleMOA(&builder, 0.0);
  LobBuilderRangeAngleDeg(&builder, kSteepUphillDeg);
  LobBuilderMaximumTime(&builder, kLargeMaxTimeSec);
  LobBuilderMinimumSpeed(&builder, 0U);
  LobBuilderStepSize(&builder, kMediumCoarseStepIn);
  LobContext medium_ctx{};
  LobBuilderBuild(&builder, &medium_ctx);
  ASSERT_EQ(medium_ctx.error, kLobErrorNone);
  LobBuilderStepSize(&builder, kHugeCoarseStepIn);
  LobContext huge_ctx{};
  LobBuilderBuild(&builder, &huge_ctx);
  ASSERT_EQ(huge_ctx.error, kLobErrorNone);
  LobBuilderDestroy(&builder);
  medium_ctx.drag_coeff = 0.0;
  huge_ctx.drag_coeff = 0.0;

  // 56 ft is reachable (< 56.81 ft) and within the 67 ft step even though the
  // stalled RK4 startup step only advanced X to ~55.83 ft.
  const lob::MoaT kAzReachable =
      lob::SolveAngleAzimuth(medium_ctx, kReachableBeforeStop);
  EXPECT_FALSE(kAzReachable.IsNaN());
  EXPECT_NEAR(kAzReachable.Value(), 0.0, kAzimuthTolMoa);

  // 90 ft is beyond the 67 ft coarse step and must stay rejected.
  EXPECT_TRUE(lob::SolveAngleAzimuth(medium_ctx, kBeyondMediumStep).IsNaN());

  // 58 ft is beyond the 56.81 ft stop inside the 600 ft step; substepping
  // recovery must detect the stop and reject it instead of returning 0 MOA.
  EXPECT_TRUE(lob::SolveAngleAzimuth(huge_ctx, kJustPastStop).IsNaN());
}

TEST_F(SolveAngleELRTest, SecantConvergesInFewerFlightsThanFixedPointAtELR) {
  constexpr lob::FeetT kExtremeRange(13500.0);
  constexpr double kAngleTolMoa = 0.01;
  const lob::RadiansT kSeed =
      lob::EstimateAerodynamicSeed(ctx, kExtremeRange, lob::FeetT(0.0));

  size_t secant_flights = 0U;
  const lob::MoaT kSecantAngle = lob::detail::SolveAngleWithFire(
      kExtremeRange, kSeed, lob::constant::kDefaultAngleTolerance,
      [&](lob::RadiansT launch_angle) {
        ++secant_flights;
        return lob::detail::FireToTarget(ctx, kExtremeRange, lob::FeetT(0.0),
                                         launch_angle,
                                         lob::DensityMode::kLapse);
      });
  ASSERT_FALSE(kSecantAngle.IsNaN());

  size_t fixed_flights = 0U;
  lob::RadiansT theta = kSeed;
  lob::FeetT f = lob::detail::FireToTarget(ctx, kExtremeRange, lob::FeetT(0.0),
                                           theta, lob::DensityMode::kLapse);
  ++fixed_flights;
  constexpr size_t kMaxFixedIters = 20U;
  lob::MoaT fixed_angle(lob::NaN());
  for (size_t i = 0; i < kMaxFixedIters && std::isfinite(f.Value()); ++i) {
    const lob::RadiansT kNext = lob::FastInverseAngle(theta, f, kExtremeRange);
    if (std::abs((kNext - theta).Value()) <=
        lob::constant::kDefaultAngleTolerance.Value()) {
      fixed_angle = lob::MoaT(kNext);
      break;
    }
    theta = kNext;
    f = lob::detail::FireToTarget(ctx, kExtremeRange, lob::FeetT(0.0), theta,
                                  lob::DensityMode::kLapse);
    ++fixed_flights;
  }
  ASSERT_FALSE(fixed_angle.IsNaN());
  EXPECT_NEAR(kSecantAngle.Value(), fixed_angle.Value(), kAngleTolMoa);
  EXPECT_LT(secant_flights, fixed_flights);
}

TEST_F(SolveAngleELRTest, ComputeSecantOrGeometricStepFallbacks) {
  constexpr lob::FeetT kRange(1000.0);
  constexpr lob::RadiansT kTheta(0.1);
  constexpr lob::RadiansT kThetaPrev(0.05);
  constexpr lob::FeetT kResidual(5.0);
  constexpr double kTol = 1e-12;
  const lob::RadiansT kGeo = lob::FastInverseAngle(kTheta, kResidual, kRange);

  // Valid slope (~800 ft/rad, within [0.25, 4.0] of geometric slope ~1010).
  constexpr lob::FeetT kValidPrev(-35.0);
  const lob::RadiansT kSecant = lob::detail::ComputeSecantOrGeometricStep(
      kTheta, kResidual, kThetaPrev, kValidPrev, kRange);
  constexpr double kExpectedSlope = 800.0;
  EXPECT_NEAR(kSecant.Value(),
              kTheta.Value() - (kResidual.Value() / kExpectedSlope), kTol);

  // Degenerate dF == 0 falls back to geometric step.
  EXPECT_DOUBLE_EQ(lob::detail::ComputeSecantOrGeometricStep(
                       kTheta, kResidual, kThetaPrev, kResidual, kRange)
                       .Value(),
                   kGeo.Value());

  // Degenerate dTheta == 0 falls back to geometric step.
  EXPECT_DOUBLE_EQ(lob::detail::ComputeSecantOrGeometricStep(
                       kTheta, kResidual, kTheta, kValidPrev, kRange)
                       .Value(),
                   kGeo.Value());

  // Slope outside [0.25, 4.0] * geometric slope falls back (negative and
  // steep).
  constexpr lob::FeetT kInvertedPrev(50.0);
  constexpr lob::FeetT kSteepPrev(-500.0);
  EXPECT_DOUBLE_EQ(lob::detail::ComputeSecantOrGeometricStep(
                       kTheta, kResidual, kThetaPrev, kInvertedPrev, kRange)
                       .Value(),
                   kGeo.Value());
  EXPECT_DOUBLE_EQ(lob::detail::ComputeSecantOrGeometricStep(
                       kTheta, kResidual, kThetaPrev, kSteepPrev, kRange)
                       .Value(),
                   kGeo.Value());

  // Out-of-bounds secant step (> kMaxAngle) falls back to geometric step.
  constexpr lob::RadiansT kNearMax(0.75);
  constexpr lob::RadiansT kNearMaxPrev(0.70);
  constexpr lob::FeetT kNegResidual(-80.0);
  constexpr lob::FeetT kNegResidualPrev(-120.0);
  const lob::RadiansT kGeoNearMax =
      lob::FastInverseAngle(kNearMax, kNegResidual, kRange);
  EXPECT_DOUBLE_EQ(
      lob::detail::ComputeSecantOrGeometricStep(
          kNearMax, kNegResidual, kNearMaxPrev, kNegResidualPrev, kRange)
          .Value(),
      kGeoNearMax.Value());
}

TEST_F(SolveAngleELRTest, ComputeSecantOrGeometricStepShallowLowerAndNan) {
  constexpr lob::FeetT kRange(1000.0);
  constexpr lob::RadiansT kTheta(0.1);
  constexpr lob::RadiansT kThetaPrev(0.05);
  constexpr lob::FeetT kResidual(5.0);
  const lob::RadiansT kGeo = lob::FastInverseAngle(kTheta, kResidual, kRange);

  constexpr lob::FeetT kShallowPrev(0.0);
  EXPECT_DOUBLE_EQ(lob::detail::ComputeSecantOrGeometricStep(
                       kTheta, kResidual, kThetaPrev, kShallowPrev, kRange)
                       .Value(),
                   kGeo.Value());

  constexpr lob::RadiansT kNearMin(-0.75);
  constexpr lob::RadiansT kNearMinPrev(-0.70);
  constexpr lob::FeetT kPosResidual(80.0);
  constexpr lob::FeetT kPosResidualPrev(120.0);
  const lob::RadiansT kGeoNearMin =
      lob::FastInverseAngle(kNearMin, kPosResidual, kRange);
  EXPECT_DOUBLE_EQ(
      lob::detail::ComputeSecantOrGeometricStep(
          kNearMin, kPosResidual, kNearMinPrev, kPosResidualPrev, kRange)
          .Value(),
      kGeoNearMin.Value());

  constexpr lob::FeetT kValidPrev(-35.0);
  EXPECT_TRUE(lob::detail::ComputeSecantOrGeometricStep(kTheta, kResidual,
                                                        kThetaPrev, kValidPrev,
                                                        lob::FeetT(lob::NaN()))
                  .IsNaN());
}

TEST_F(SolveAngleELRTest, SolveAngleWithFireRecoversFromTerminalSecantStep) {
  constexpr lob::FeetT kRange(1000.0);
  constexpr lob::RadiansT kSeed(0.0);
  constexpr double kKneeRad = 0.03;
  constexpr double kRootRad = 0.05;
  constexpr double kTerminalAngleRad = 0.055;
  constexpr double kLowerSlope = 500.0;
  constexpr double kUpperSlope = 750.0;
  constexpr double kKneeResidualFt = -15.0;
  constexpr double kMoaTol = 0.05;

  size_t nan_evals = 0U;
  auto fire_with_cutoff = [&](lob::RadiansT angle) -> lob::FeetT {
    if (angle.Value() > kTerminalAngleRad) {
      ++nan_evals;
      return lob::FeetT(lob::NaN());
    }
    if (angle.Value() <= kKneeRad) {
      return lob::FeetT(kKneeResidualFt +
                        (kLowerSlope * (angle.Value() - kKneeRad)));
    }
    return lob::FeetT(kUpperSlope * (angle.Value() - kRootRad));
  };

  const lob::MoaT kSolved = lob::detail::SolveAngleWithFire(
      kRange, kSeed, lob::constant::kDefaultAngleTolerance, fire_with_cutoff);
  ASSERT_FALSE(kSolved.IsNaN());
  EXPECT_GE(nan_evals, 1U);
  EXPECT_NEAR(kSolved.Value(), lob::MoaT(lob::RadiansT(kRootRad)).Value(),
              kMoaTol);

  // If the geometric fallback also hits a terminal state, return NaN cleanly.
  constexpr double kStrictCutoffRad = 0.04;
  auto fire_strict_cutoff = [&](lob::RadiansT angle) -> lob::FeetT {
    if (angle.Value() > kStrictCutoffRad) {
      return lob::FeetT(lob::NaN());
    }
    return lob::FeetT(kKneeResidualFt +
                      (kLowerSlope * (angle.Value() - kKneeRad)));
  };
  const lob::MoaT kUnreachable = lob::detail::SolveAngleWithFire(
      kRange, kSeed, lob::constant::kDefaultAngleTolerance, fire_strict_cutoff);
  EXPECT_TRUE(kUnreachable.IsNaN());
}

TEST_F(SolveAngleELRTest, DeltaContinuationExtrapolatesQuadratic) {
  constexpr double kTol = 1e-9;
  constexpr double kR1 = 300.0;
  constexpr double kR2 = 600.0;
  constexpr double kR3 = 900.0;
  constexpr double kR4 = 1200.0;
  constexpr double kLinearCoeff = 1e-4;
  constexpr double kQuadCoeff = 1e-7;
  constexpr double kQuadRatioScale = 4.0;
  lob::detail::DeltaContinuation cont;

  EXPECT_DOUBLE_EQ(cont.Predict(kR1), 0.0);

  auto poly = [=](double r) {
    return (kLinearCoeff * r) + (kQuadCoeff * r * r);
  };
  cont.Record(kR1, poly(kR1));
  EXPECT_NEAR(cont.Predict(kR2), poly(kR1) * kQuadRatioScale, kTol);

  cont.Record(kR2, poly(kR2));
  EXPECT_NEAR(cont.Predict(kR3), poly(kR3), kTol);

  cont.Record(kR3, poly(kR3));
  EXPECT_NEAR(cont.Predict(kR4), poly(kR4), kTol);
}

TEST_F(SolveAngleELRTest, DeltaContinuationClampsAndGuardsEdges) {
  constexpr double kR1 = 300.0;
  constexpr double kR2 = 600.0;
  constexpr double kWideRange = 6000.0;
  constexpr double kLargeDelta = 100.0;
  constexpr double kHugeDelta = 500.0;
  constexpr double kMaxClampMoa = 300.0;

  lob::detail::DeltaContinuation clamp_pos;
  clamp_pos.Record(kR1, kLargeDelta);
  EXPECT_DOUBLE_EQ(clamp_pos.Predict(kR2), kMaxClampMoa);

  lob::detail::DeltaContinuation clamp_neg;
  clamp_neg.Record(kR1, -kLargeDelta);
  EXPECT_DOUBLE_EQ(clamp_neg.Predict(kR2), -kMaxClampMoa);

  lob::detail::DeltaContinuation wide_single;
  wide_single.Record(kR1, 1.0);
  EXPECT_DOUBLE_EQ(wide_single.Predict(kWideRange), 0.0);

  lob::detail::DeltaContinuation deg_dup;
  deg_dup.Record(kR1, 1.0);
  deg_dup.Record(kR1, kHugeDelta);
  EXPECT_DOUBLE_EQ(deg_dup.Predict(kR2), kMaxClampMoa);
}

TEST_F(SolveAngleELRTest, DeltaContinuationGuardsNonFiniteAndZeroAnchors) {
  constexpr double kR1 = 300.0;
  constexpr double kR2 = 600.0;

  lob::detail::DeltaContinuation deg_single;
  deg_single.Record(0.0, 1.0);
  EXPECT_DOUBLE_EQ(deg_single.Predict(kR1), 0.0);
  EXPECT_DOUBLE_EQ(deg_single.Predict(lob::NaN()), 0.0);

  lob::detail::DeltaContinuation nan_delta;
  nan_delta.Record(kR1, lob::NaN());
  EXPECT_DOUBLE_EQ(nan_delta.Predict(kR2), 0.0);
}

TEST_F(SolveAngleELRTest, FireToTargetOvershootMaxTimeReturnsNaN) {
  constexpr uint16_t kCoarseStepIn = 7200U;
  constexpr double kShortMaxTimeSec = 0.01;
  constexpr lob::FeetT kMidStepRange(300.0);
  LobBuilder builder{};
  LobBuilderInit(&builder);
  LobBuilderBallisticCoefficientPsi(&builder, kTestBC);
  LobBuilderInitialVelocityFps(&builder, kTestMuzzleVelocity);
  LobBuilderZeroAngleMOA(&builder, kTestZeroAngle);
  LobBuilderStepSize(&builder, kCoarseStepIn);
  LobContext coarse_ctx{};
  LobBuilderBuild(&builder, &coarse_ctx);
  ASSERT_EQ(coarse_ctx.error, kLobErrorNone);
  LobBuilderDestroy(&builder);
  coarse_ctx.max_time = kShortMaxTimeSec;

  const auto kResidual =
      lob::detail::FireToTarget(coarse_ctx, kMidStepRange, lob::FeetT(0.0),
                                lob::RadiansT(0.0), lob::DensityMode::kFixed);
  EXPECT_TRUE(kResidual.IsNaN());
}

TEST_F(SolveAngleELRTest, SolveAngleAzimuthImplAngleOORReturnsNaN) {
  constexpr lob::FeetT kTargetRange(300.0);
  constexpr double kHugeZDistance = 1e6;
  auto bad_step = [&](const LobContext&, lob::TrajectoryStateT* s,
                      lob::spline::CurveView*, lob::FeetT range) {
    *s = lob::TrajectoryStateT(
        lob::CartesianT<lob::FeetT>(range, lob::FeetT(0.0),
                                    lob::FeetT(kHugeZDistance)),
        s->V());
  };
  const auto kResult = lob::detail::SolveAngleAzimuthImpl(
      ctx, kTargetRange, lob::RadiansT(0.0),
      lob::constant::kDefaultAngleTolerance, bad_step);
  EXPECT_TRUE(kResult.IsNaN());
}

TEST_F(SolveAngleELRTest, SolveAngleAzimuthImplExhaustionReturnsNaN) {
  constexpr lob::FeetT kTargetRange(300.0);
  constexpr double kOscillationOffsetFt = 10.0;
  constexpr lob::RadiansT kTightTolerance(1e-12);
  auto oscillating_step = [&](const LobContext&, lob::TrajectoryStateT* s,
                              lob::spline::CurveView*, lob::FeetT range) {
    static bool flip = false;
    flip = !flip;
    *s = lob::TrajectoryStateT(
        lob::CartesianT<lob::FeetT>(
            range, lob::FeetT(0.0),
            lob::FeetT(flip ? kOscillationOffsetFt : -kOscillationOffsetFt)),
        s->V());
  };
  const auto kResult = lob::detail::SolveAngleAzimuthImpl(
      ctx, kTargetRange, lob::RadiansT(0.0), kTightTolerance, oscillating_step);
  EXPECT_TRUE(kResult.IsNaN());
}

TEST_F(SolveAngleELRTest,
       EstimateDragPerDistanceHandlesNonFiniteAndNonPositiveDrag) {
  constexpr double kTestVelocityFps = 3000.0;
  constexpr double kNegativeDragCoeff = -0.1;

  LobContext nan_curve_ctx = ctx;
  const float kFloatNaN = std::numeric_limits<float>::quiet_NaN();
  std::fill(std::begin(nan_curve_ctx.drags), std::end(nan_curve_ctx.drags),
            kFloatNaN);
  EXPECT_DOUBLE_EQ(
      lob::EstimateDragPerDistance(nan_curve_ctx, kTestVelocityFps), 0.0);

  LobContext nan_coeff_ctx = ctx;
  nan_coeff_ctx.drag_coeff = lob::NaN<double>();
  EXPECT_DOUBLE_EQ(
      lob::EstimateDragPerDistance(nan_coeff_ctx, kTestVelocityFps), 0.0);

  LobContext inf_coeff_ctx = ctx;
  inf_coeff_ctx.drag_coeff = std::numeric_limits<double>::infinity();
  EXPECT_DOUBLE_EQ(
      lob::EstimateDragPerDistance(inf_coeff_ctx, kTestVelocityFps), 0.0);

  LobContext zero_coeff_ctx = ctx;
  zero_coeff_ctx.drag_coeff = 0.0;
  EXPECT_DOUBLE_EQ(
      lob::EstimateDragPerDistance(zero_coeff_ctx, kTestVelocityFps), 0.0);

  LobContext neg_coeff_ctx = ctx;
  neg_coeff_ctx.drag_coeff = kNegativeDragCoeff;
  EXPECT_DOUBLE_EQ(
      lob::EstimateDragPerDistance(neg_coeff_ctx, kTestVelocityFps), 0.0);
}

TEST_F(SolveAngleELRTest, SeedEstimatorsDefaultNaNContextFieldsToZero) {
  constexpr lob::FeetT kRange(300.0);

  LobContext zero_optic_ctx = ctx;
  zero_optic_ctx.optic_height = 0.0;
  LobContext nan_optic_ctx = ctx;
  nan_optic_ctx.optic_height = lob::NaN<double>();
  const lob::RadiansT kZeroOpticSeed =
      lob::EstimateAerodynamicSeed(zero_optic_ctx, kRange, lob::FeetT(0.0));
  const lob::RadiansT kNanOpticSeed =
      lob::EstimateAerodynamicSeed(nan_optic_ctx, kRange, lob::FeetT(0.0));
  EXPECT_DOUBLE_EQ(kNanOpticSeed.Value(), kZeroOpticSeed.Value());

  const lob::RadiansT kZeroImpactSeed =
      lob::EstimateAerodynamicSeed(ctx, kRange, lob::FeetT(0.0));
  const lob::RadiansT kNanImpactSeed =
      lob::EstimateAerodynamicSeed(ctx, kRange, lob::FeetT(lob::NaN<double>()));
  EXPECT_DOUBLE_EQ(kNanImpactSeed.Value(), kZeroImpactSeed.Value());

  LobContext zero_jump_ctx = ctx;
  zero_jump_ctx.aerodynamic_jump = 0.0;
  LobContext nan_jump_ctx = ctx;
  nan_jump_ctx.aerodynamic_jump = lob::NaN<double>();
  const lob::RadiansT kZeroJumpSeed =
      lob::EstimateAerodynamicSeed(zero_jump_ctx, kRange, lob::FeetT(0.0));
  const lob::RadiansT kNanJumpSeed =
      lob::EstimateAerodynamicSeed(nan_jump_ctx, kRange, lob::FeetT(0.0));
  EXPECT_DOUBLE_EQ(kNanJumpSeed.Value(), kZeroJumpSeed.Value());

  LobContext nan_offset_ctx = ctx;
  nan_offset_ctx.optic_offset = lob::NaN<double>();
  EXPECT_DOUBLE_EQ(lob::EstimateAzimuthSeed(nan_offset_ctx, kRange).Value(),
                   0.0);
}

TEST_F(SolveAngleELRTest,
       FireStateToTargetTerminatesOnStalledLaunchAndSpeedBoundaries) {
  constexpr lob::FeetT kTargetRange(100.0);
  const lob::TrajectoryStateT kStalledInitial(
      lob::CartesianT<lob::FeetT>(lob::FeetT(0.0)),
      lob::CartesianT<lob::FpsT>(lob::FpsT(0.0)));
  const lob::TrajectoryStateT kStalledResult = lob::detail::FireStateToTarget(
      ctx, kStalledInitial, kTargetRange, lob::DensityMode::kFixed);
  EXPECT_TRUE(kStalledResult.P().X().IsNaN());

  // Launch speed (1000 fps) > minimum_speed (900 fps) while Vx (~866 fps) <=
  // minimum_speed at 30 deg: launch is not terminal and target at 1 ft
  // remains above minimum_speed.
  constexpr uint16_t kLaunchSpeedFps = 1000U;
  constexpr uint16_t kBetweenVxAndMagFps = 900U;
  constexpr double kThirtyDeg = 30.0;
  constexpr lob::FeetT kShortRange(1.0);
  LobContext angled_ctx = BuildContext(kTestBC, kLaunchSpeedFps);
  angled_ctx.minimum_speed = kBetweenVxAndMagFps;
  const lob::FeetT kAngledResidual = lob::detail::FireToTarget(
      angled_ctx, kShortRange, lob::FeetT(0.0),
      lob::RadiansT(lob::DegreesT(kThirtyDeg)), lob::DensityMode::kFixed);
  EXPECT_FALSE(kAngledResidual.IsNaN());

  // Coarse step drops interpolated target speed below minimum_speed while
  // staying within max_time.
  constexpr double kLowBC = 0.08;
  constexpr uint16_t kHighSpeedFps = 2700U;
  constexpr uint16_t kMinSpeedBelowLaunchFps = 2500U;
  constexpr uint16_t kCoarseStepIn = 7200U;
  constexpr lob::FeetT kMidStepRange(300.0);
  LobBuilder builder{};
  LobBuilderInit(&builder);
  LobBuilderBallisticCoefficientPsi(&builder, kLowBC);
  LobBuilderInitialVelocityFps(&builder, kHighSpeedFps);
  LobBuilderZeroAngleMOA(&builder, kTestZeroAngle);
  LobBuilderMinimumSpeed(&builder, kMinSpeedBelowLaunchFps);
  LobBuilderStepSize(&builder, kCoarseStepIn);
  LobContext coarse_ctx{};
  LobBuilderBuild(&builder, &coarse_ctx);
  ASSERT_EQ(coarse_ctx.error, kLobErrorNone);
  LobBuilderDestroy(&builder);

  const lob::FeetT kDroppedBelowMin =
      lob::detail::FireToTarget(coarse_ctx, kMidStepRange, lob::FeetT(0.0),
                                lob::RadiansT(0.0), lob::DensityMode::kFixed);
  EXPECT_TRUE(kDroppedBelowMin.IsNaN());
}

TEST_F(SolveAngleELRTest,
       DeltaContinuationGuardsNonPositiveAndBackwardTargets) {
  constexpr double kR1 = 300.0;
  constexpr double kR2 = 600.0;
  constexpr double kR3 = 900.0;
  constexpr double kHalfR1 = 150.0;
  constexpr double kBackR2 = 450.0;
  constexpr double kNegRange = -50.0;
  constexpr double kD1 = 1.0;
  constexpr double kD2 = 2.0;
  constexpr double kD3 = 3.0;

  lob::detail::DeltaContinuation single;
  single.Record(kR1, kD1);
  EXPECT_DOUBLE_EQ(single.Predict(0.0), 0.0);
  EXPECT_DOUBLE_EQ(single.Predict(kNegRange), 0.0);
  EXPECT_DOUBLE_EQ(single.Predict(kHalfR1), 0.0);

  lob::detail::DeltaContinuation dup_first;
  dup_first.Record(kR1, kD1);
  dup_first.Record(kR1, kD2);
  dup_first.Record(kR2, kD3);
  EXPECT_DOUBLE_EQ(dup_first.Predict(kR3), kD3);

  lob::detail::DeltaContinuation backward;
  backward.Record(kR1, kD1);
  backward.Record(kR2, kD2);
  EXPECT_DOUBLE_EQ(backward.Predict(kR2), kD2);
  EXPECT_DOUBLE_EQ(backward.Predict(kBackR2), kD2);
}

TEST_F(SolveAngleELRTest,
       SolveAngleELRDefaultSeedMatchesExplicitAerodynamicSeed) {
  constexpr double kRangeYds = 200.0;
  const lob::FeetT kRange = lob::FeetT(lob::YardT(kRangeYds));
  const lob::RadiansT kExplicitSeed =
      lob::EstimateAerodynamicSeed(ctx, kRange, lob::FeetT(0.0));
  const lob::MoaT kExplicitAngle =
      lob::SolveAngleELR(ctx, kRange, lob::FeetT(0.0), kExplicitSeed);
  const lob::MoaT kDefaultAngle = lob::SolveAngleELR(ctx, kRange);

  ASSERT_FALSE(kExplicitAngle.IsNaN());
  ASSERT_FALSE(kDefaultAngle.IsNaN());
  EXPECT_DOUBLE_EQ(kDefaultAngle.Value(), kExplicitAngle.Value());
}

TEST_F(SolveAngleELRTest,
       SolveAngleELRWithStateCapturesTargetStateAndGuardsNullAndFail) {
  constexpr double kRangeYds = 1000.0;
  const lob::FeetT kRange = lob::FeetT(lob::YardT(kRangeYds));
  const lob::RadiansT kDefaultSeed =
      lob::EstimateAerodynamicSeed(ctx, kRange, lob::FeetT(0.0));
  lob::TrajectoryStateT state;
  const lob::MoaT kWithState = lob::SolveAngleELRWithState(
      ctx, kRange, lob::FeetT(0.0), kDefaultSeed, &state);
  const lob::MoaT kExpected = lob::SolveAngleELR(ctx, kRange);
  ASSERT_FALSE(kWithState.IsNaN());
  EXPECT_DOUBLE_EQ(kWithState.Value(), kExpected.Value());
  EXPECT_NEAR(state.P().X().Value(), kRange.Value(), 1e-6);
  EXPECT_GT(state.V().Magnitude().Value(), 0.0);
  EXPECT_GT(state.TOF().Value(), 0.0);
  // The published state must belong to the returned angle, not an earlier one.
  const lob::TrajectoryStateT kAtReturned = lob::detail::FireStateToTarget(
      ctx, lob::detail::MakeInitialState(ctx, lob::RadiansT(kWithState)),
      kRange, lob::DensityMode::kLapse, nullptr);
  EXPECT_DOUBLE_EQ(state.V().X().Value(), kAtReturned.V().X().Value());
  EXPECT_DOUBLE_EQ(state.TOF().Value(), kAtReturned.TOF().Value());

  const lob::MoaT kNullPtrState = lob::SolveAngleELRWithState(
      ctx, kRange, lob::FeetT(0.0), lob::RadiansT(lob::NaN<double>()), nullptr);
  EXPECT_DOUBLE_EQ(kNullPtrState.Value(), kExpected.Value());

  const lob::MoaT kUnreachable = lob::SolveAngleELRWithState(
      ctx, lob::FeetT(100000.0), lob::FeetT(0.0), lob::RadiansT(0.0), &state);
  EXPECT_TRUE(kUnreachable.IsNaN());
}

TEST(SolveAngleWithFireTest, ReturnsRefinedAngleWithinTolerance) {
  constexpr double kTargetAngleRad = 0.01;
  constexpr double kSeedRad = 0.01005;
  const lob::FeetT kRange(3000.0);
  const lob::RadiansT kTolerance(lob::MoaT(1.0));
  int calls = 0;
  const lob::MoaT kSolved = lob::detail::SolveAngleWithFire(
      kRange, lob::RadiansT(kSeedRad), kTolerance, [&](lob::RadiansT angle) {
        ++calls;
        return lob::FeetT(kRange.Value() * (std::tan(angle.Value()) -
                                            std::tan(kTargetAngleRad)));
      });
  ASSERT_FALSE(kSolved.IsNaN());
  EXPECT_EQ(calls, 1);
  EXPECT_NEAR(lob::RadiansT(kSolved).Value(), kTargetAngleRad, 1e-8);
}

LobContext BuildCoupledZeroContext(double bc, uint16_t velocity_fps,
                                   double zero_dist_yds, double wind_speed_mph,
                                   bool with_offset_and_coriolis) {
  constexpr double kWindHeadingDeg = 90.0;
  constexpr double kOpticHeightIn = 1.5;
  constexpr double kOpticOffsetIn = 1.25;
  constexpr double kLatitudeDeg = 45.0;
  constexpr double kAzimuthDeg = 30.0;
  LobBuilder builder{};
  LobBuilderInit(&builder);
  LobBuilderBallisticCoefficientPsi(&builder, bc);
  LobBuilderInitialVelocityFps(&builder, velocity_fps);
  LobBuilderZeroDistanceYds(&builder, zero_dist_yds);
  LobBuilderWindSpeedMph(&builder, wind_speed_mph);
  LobBuilderWindHeadingDeg(&builder, kWindHeadingDeg);
  if (with_offset_and_coriolis) {
    LobBuilderOpticHeightInches(&builder, kOpticHeightIn);
    LobBuilderOpticLateralOffsetInches(&builder, kOpticOffsetIn);
    LobBuilderLatitudeDeg(&builder, kLatitudeDeg);
    LobBuilderAzimuthDeg(&builder, kAzimuthDeg);
  }
  LobContext ctx{};
  LobBuilderBuild(&builder, &ctx);
  EXPECT_EQ(ctx.error, kLobErrorNone);
  LobBuilderDestroy(&builder);
  return ctx;
}

TEST(SolveAngleTest, SolveZeroAnglesConvergesAndMatches1DSolvers) {
  constexpr double kBc = 0.436;
  constexpr uint16_t kVelocityFps = 2800U;
  constexpr double kZeroDistYds = 200.0;
  constexpr uint32_t kZeroDistFt = 600U;
  constexpr double kWindSpeedMph = 12.0;
  const LobContext kCtx =
      BuildCoupledZeroContext(kBc, kVelocityFps, kZeroDistYds, kWindSpeedMph,
                              /*with_offset_and_coriolis=*/true);
  ASSERT_EQ(kCtx.error, kLobErrorNone);

  const lob::FeetT kRange = lob::FeetT(lob::YardT(kZeroDistYds));
  const lob::ZeroAngles kSolved = lob::SolveZeroAngles(kCtx, kRange);
  ASSERT_FALSE(std::isnan(kSolved.elevation));
  ASSERT_FALSE(std::isnan(kSolved.azimuth));

  constexpr double kMoaTol = 0.01;
  EXPECT_NEAR(kSolved.elevation.Value(), kCtx.zero_angle, kMoaTol);
  EXPECT_NEAR(kSolved.azimuth.Value(), kCtx.zero_azimuth, kMoaTol);

  const lob::MoaT kElev1D = lob::SolveAngle(kCtx, kRange);
  const lob::MoaT kAz1D = lob::SolveAngleAzimuth(kCtx, kRange);
  EXPECT_NEAR(kSolved.elevation.Value(), kElev1D.Value(), kMoaTol);
  EXPECT_NEAR(kSolved.azimuth.Value(), kAz1D.Value(), kMoaTol);

  LobOutput out{};
  ASSERT_EQ(LobSolve(&kCtx, &kZeroDistFt, &out, 1U), 1U);
  constexpr double kResidualTolIn = 0.05;
  EXPECT_NEAR(out.elevation, 0.0, kResidualTolIn);
  EXPECT_NEAR(out.deflection, 0.0, kResidualTolIn);
}

TEST(SolveAngleTest, SolveZeroAnglesExplicitSeedsMatchDefault) {
  constexpr double kBc = 0.436;
  constexpr uint16_t kVelocityFps = 2800U;
  constexpr double kZeroDistYds = 200.0;
  constexpr double kWindSpeedMph = 10.0;
  const LobContext kCtx =
      BuildCoupledZeroContext(kBc, kVelocityFps, kZeroDistYds, kWindSpeedMph,
                              /*with_offset_and_coriolis=*/false);
  ASSERT_EQ(kCtx.error, kLobErrorNone);

  const lob::FeetT kRange = lob::FeetT(lob::YardT(kZeroDistYds));
  const lob::RadiansT kElevSeed =
      lob::EstimateAerodynamicSeed(kCtx, kRange, lob::FeetT(0.0));
  const lob::RadiansT kAzSeed = lob::EstimateAzimuthSeed(kCtx, kRange);
  const lob::ZeroAngles kSeeded =
      lob::SolveZeroAngles(kCtx, kRange, lob::FeetT(0.0), kElevSeed, kAzSeed);
  ASSERT_FALSE(std::isnan(kSeeded.elevation));
  ASSERT_FALSE(std::isnan(kSeeded.azimuth));

  constexpr double kExactTolMoa = 1.0e-6;
  EXPECT_NEAR(kSeeded.elevation.Value(), kCtx.zero_angle, kExactTolMoa);
  EXPECT_NEAR(kSeeded.azimuth.Value(), kCtx.zero_azimuth, kExactTolMoa);
}

TEST(SolveAngleTest, SolveZeroAnglesUnreachableReturnsNaN) {
  constexpr double kBc = 0.436;
  constexpr uint16_t kVelocityFps = 2800U;
  constexpr double kZeroDistYds = 200.0;
  constexpr double kWindSpeedMph = 10.0;
  LobContext ctx =
      BuildCoupledZeroContext(kBc, kVelocityFps, kZeroDistYds, kWindSpeedMph,
                              /*with_offset_and_coriolis=*/false);
  ASSERT_EQ(ctx.error, kLobErrorNone);

  const lob::FeetT kRange = lob::FeetT(lob::YardT(kZeroDistYds));
  constexpr double kHugeImpactFt = 1.0e5;
  const lob::ZeroAngles kElevOor =
      lob::SolveZeroAngles(ctx, kRange, lob::FeetT(kHugeImpactFt));
  EXPECT_TRUE(std::isnan(kElevOor.elevation));
  EXPECT_TRUE(std::isnan(kElevOor.azimuth));

  constexpr double kShortMaxTimeSec = 0.05;
  ctx.max_time = kShortMaxTimeSec;
  const lob::ZeroAngles kTimedOut = lob::SolveZeroAngles(ctx, kRange);
  EXPECT_TRUE(std::isnan(kTimedOut.elevation));
  EXPECT_TRUE(std::isnan(kTimedOut.azimuth));
}

lob::FeetT EvalPiecewiseWithCutoff(double angle_rad, double cutoff_rad,
                                   size_t* pnan_count) {
  constexpr double kKneeRad = 0.03;
  constexpr double kRootRad = 0.05;
  constexpr double kLowerSlope = 500.0;
  constexpr double kUpperSlope = 750.0;
  constexpr double kKneeResidualFt = -15.0;
  if (angle_rad > cutoff_rad) {
    ++(*pnan_count);
    return lob::FeetT(lob::NaN());
  }
  if (angle_rad <= kKneeRad) {
    return lob::FeetT(kKneeResidualFt + (kLowerSlope * (angle_rad - kKneeRad)));
  }
  return lob::FeetT(kUpperSlope * (angle_rad - kRootRad));
}

TEST(SolveAngleTest, SolveZeroAnglesWithFireRecoversElevationSecant) {
  constexpr lob::FeetT kRange(1000.0);
  constexpr lob::RadiansT kZeroSeed(0.0);
  constexpr double kRootRad = 0.05;
  constexpr double kTerminalAngleRad = 0.055;
  constexpr double kMoaTol = 0.05;

  size_t theta_nans = 0U;
  const lob::ZeroAngles kRecovered = lob::detail::SolveZeroAnglesWithFire(
      kRange, kZeroSeed, kZeroSeed, lob::constant::kDefaultAngleTolerance,
      [&](lob::RadiansT theta,
          lob::RadiansT /*phi*/) -> lob::detail::Residual2D {
        return {EvalPiecewiseWithCutoff(theta.Value(), kTerminalAngleRad,
                                        &theta_nans),
                lob::FeetT(0.0)};
      });
  ASSERT_FALSE(std::isnan(kRecovered.elevation));
  ASSERT_FALSE(std::isnan(kRecovered.azimuth));
  EXPECT_GE(theta_nans, 1U);
  EXPECT_NEAR(kRecovered.elevation.Value(),
              lob::MoaT(lob::RadiansT(kRootRad)).Value(), kMoaTol);
}

TEST(SolveAngleTest, SolveZeroAnglesWithFireRecoversAzimuthSecant) {
  constexpr lob::FeetT kRange(1000.0);
  constexpr lob::RadiansT kZeroSeed(0.0);
  constexpr double kRootRad = 0.05;
  constexpr double kTerminalAngleRad = 0.055;
  constexpr double kMoaTol = 0.05;

  size_t phi_nans = 0U;
  const lob::ZeroAngles kRecovered = lob::detail::SolveZeroAnglesWithFire(
      kRange, kZeroSeed, kZeroSeed, lob::constant::kDefaultAngleTolerance,
      [&](lob::RadiansT /*theta*/,
          lob::RadiansT phi) -> lob::detail::Residual2D {
        return {
            lob::FeetT(0.0),
            EvalPiecewiseWithCutoff(phi.Value(), kTerminalAngleRad, &phi_nans)};
      });
  ASSERT_FALSE(std::isnan(kRecovered.elevation));
  ASSERT_FALSE(std::isnan(kRecovered.azimuth));
  EXPECT_GE(phi_nans, 1U);
  EXPECT_NEAR(kRecovered.azimuth.Value(),
              lob::MoaT(lob::RadiansT(kRootRad)).Value(), kMoaTol);
}

TEST(SolveAngleTest, SolveZeroAnglesWithFireGeometricNaNReturnsNaN) {
  constexpr lob::FeetT kRange(1000.0);
  constexpr lob::RadiansT kZeroSeed(0.0);
  constexpr double kStrictCutoffRad = 0.04;

  size_t strict_nans = 0U;
  const lob::ZeroAngles kUnreachable = lob::detail::SolveZeroAnglesWithFire(
      kRange, kZeroSeed, kZeroSeed, lob::constant::kDefaultAngleTolerance,
      [&](lob::RadiansT theta,
          lob::RadiansT /*phi*/) -> lob::detail::Residual2D {
        return {EvalPiecewiseWithCutoff(theta.Value(), kStrictCutoffRad,
                                        &strict_nans),
                lob::FeetT(0.0)};
      });
  EXPECT_TRUE(std::isnan(kUnreachable.elevation));
  EXPECT_TRUE(std::isnan(kUnreachable.azimuth));
}

}  // namespace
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
