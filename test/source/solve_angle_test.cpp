// Copyright (c) 2025  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

#include "solve_angle.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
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
  ctx.velocity = 0;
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
