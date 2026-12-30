// Copyright (c) 2025  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "eng_units.hpp"
#include "lob/lob.h"
#include "lob/lob.hpp"
#include "solve_angle.hpp"

namespace tests {

struct LobInverseTest : public testing::Test {
  const double kTestBC = 0.436;
  const uint16_t kTestMuzzleVelocity = 3100U;
  const double kTestZeroAngle = 6.11;
  const uint32_t kRangeYd100 = 300U;
  const uint32_t kRangeYd300 = 900U;
  const uint32_t kRangeYd600 = 1800U;
  const uint32_t kRangeYd1000 = 3000U;
  const double kWindSpeed = 5.0;

  lob::Context MakeTestContext(double bc, uint16_t mv) const {
    lob::Context result = lob::Builder()
                              .BallisticCoefficientPsi(bc)
                              .InitialVelocityFps(mv)
                              .ZeroAngleMOA(kTestZeroAngle)
                              .WindHeading(lob::ClockAngleT::kIII)
                              .WindSpeedMph(kWindSpeed)
                              .Build();
    EXPECT_EQ(result.error, lob::ErrorT::kNone);
    return result;
  }

  lob::Context context{};

  void SetUp() override {
    context = MakeTestContext(kTestBC, kTestMuzzleVelocity);
  }
};

TEST_F(LobInverseTest, SolveInverseSingleRangeReturnsOne) {
  lob::Output out{};
  const size_t kSize = lob::SolveInverse(context, kRangeYd300, &out);
  EXPECT_EQ(kSize, 1U);
  EXPECT_TRUE(std::isfinite(out.elevation));
  EXPECT_TRUE(std::isfinite(out.deflection));
}

TEST_F(LobInverseTest, SolveInverseSingleRangeMoaScale) {
  lob::Output out{};
  ASSERT_EQ(lob::SolveInverse(context, kRangeYd300, &out), 1U);
  EXPECT_NEAR(out.elevation, 0.0, 1.0);
}

TEST_F(LobInverseTest, SolveInverseAngleLimitedToQuadrant) {
  lob::Output out{};
  ASSERT_EQ(lob::SolveInverse(context, kRangeYd1000, &out), 1U);
  EXPECT_GT(out.elevation, 0.0);
  EXPECT_LT(std::fabs(out.elevation), 45.0 * 60.0);
}

TEST_F(LobInverseTest, SolveInverseArrayReturnsCount) {
  const std::array<uint32_t, 3> kRanges = {kRangeYd300, kRangeYd600,
                                           kRangeYd1000};
  std::array<lob::Output, 3> outs{};
  const size_t kSize = lob::SolveInverse(context, kRanges, &outs);
  EXPECT_EQ(kSize, kRanges.size());
}

TEST_F(LobInverseTest, SolveInverseAdjustmentGrowsWithRange) {
  const std::array<uint32_t, 3> kRanges = {kRangeYd300, kRangeYd600,
                                           kRangeYd1000};
  std::array<lob::Output, 3> outs{};
  ASSERT_EQ(lob::SolveInverse(context, kRanges, &outs), kRanges.size());
  EXPECT_GT(outs[2].elevation, outs[1].elevation);
  EXPECT_GT(outs[1].elevation, outs[0].elevation);
  EXPECT_TRUE(std::isfinite(outs[0].elevation));
  EXPECT_TRUE(std::isfinite(outs[1].elevation));
  EXPECT_TRUE(std::isfinite(outs[2].elevation));
}

TEST_F(LobInverseTest, SolveInverseRawPointerOverload) {
  const std::array<uint32_t, 2> kRanges = {kRangeYd300, kRangeYd600};
  std::array<lob::Output, 2> outs{};
  const size_t kSize =
      lob::SolveInverse(context, kRanges.data(), outs.data(), kRanges.size());
  EXPECT_EQ(kSize, kRanges.size());
}

TEST_F(LobInverseTest, SolveInverseInvalidContextReturnsZero) {
  const lob::Context kBad{};
  lob::Output out{};
  EXPECT_EQ(lob::SolveInverse(kBad, kRangeYd300, &out), 0U);
}

TEST_F(LobInverseTest, SolveInverseNonMonotonicRangesReturnsZero) {
  const std::array<uint32_t, 2> kRanges = {kRangeYd300, kRangeYd100};
  std::array<lob::Output, 2> outs{};
  EXPECT_EQ(lob::SolveInverse(context, kRanges, &outs), 0U);
}

TEST_F(LobInverseTest, SolveInverseFlipsSignsOfElevationAndDeflection) {
  lob::Output forward{};
  lob::Output inverse{};
  ASSERT_EQ(lob::Solve(context, kRangeYd300, &forward), 1U);
  ASSERT_EQ(lob::SolveInverse(context, kRangeYd300, &inverse), 1U);
  EXPECT_NE(std::signbit(forward.elevation), std::signbit(inverse.elevation));
  EXPECT_NE(std::signbit(forward.deflection), std::signbit(inverse.deflection));
}

TEST_F(LobInverseTest, SolveInverseCombinesForwardSolveAndOneStepCorrection) {
  lob::Output forward{};
  ASSERT_EQ(lob::Solve(context, kRangeYd300, &forward), 1U);
  lob::Output inverse{};
  ASSERT_EQ(lob::SolveInverse(context, kRangeYd300, &inverse), 1U);
  const lob::RadiansT kTheta =
      lob::RadiansT(lob::MoaT(context.zero_angle + context.aerodynamic_jump));
  const double kExpected =
      lob::MoaT(lob::FastInverseAngle(kTheta,
                                      lob::FeetT(lob::InchT(forward.elevation)),
                                      lob::FeetT(forward.range)) -
                kTheta)
          .Value();
  EXPECT_DOUBLE_EQ(inverse.elevation, kExpected);
}

TEST(LobELRInverseTest, SolveInverseELRRejectsInvalidArguments) {
  const uint32_t kRange = 300U;
  LobOutput out{};
  const LobContext kBad{};
  EXPECT_EQ(LobSolveInverseELR(nullptr, &kRange, &out, 1U), 0U);
  EXPECT_EQ(LobSolveInverseELR(&kBad, nullptr, &out, 1U), 0U);
  EXPECT_EQ(LobSolveInverseELR(&kBad, &kRange, nullptr, 1U), 0U);
  EXPECT_EQ(LobSolveInverseELR(&kBad, &kRange, &out, 0U), 0U);
}

TEST(LobELRInverseTest, SolveInverseELRZeroRangeReturnsZeroAdjustment) {
  const double kTestBC = 0.436;
  const uint16_t kTestMuzzleVelocity = 3100U;
  const double kTestZeroAngle = 6.11;
  LobBuilder builder{};
  LobBuilderInit(&builder);
  LobBuilderBallisticCoefficientPsi(&builder, kTestBC);
  LobBuilderInitialVelocityFps(&builder, kTestMuzzleVelocity);
  LobBuilderZeroAngleMOA(&builder, kTestZeroAngle);
  LobContext ctx{};
  LobBuilderBuild(&builder, &ctx);
  ASSERT_EQ(ctx.error, kLobErrorNone);
  LobBuilderDestroy(&builder);
  const std::array<uint32_t, 2> kRanges = {0U, 900U};
  std::array<LobOutput, 2> outs{};
  ASSERT_EQ(LobSolveInverseELR(&ctx, kRanges.data(), outs.data(), outs.size()),
            kRanges.size());
  EXPECT_DOUBLE_EQ(outs.at(0).elevation, 0.0);
  EXPECT_DOUBLE_EQ(outs.at(0).deflection, 0.0);
  EXPECT_TRUE(std::isfinite(outs.at(1).elevation));
}

TEST(LobELRInverseTest, CheapInverseMatchesELRToAngleToleranceAt1000Yd) {
  const double kTestBC = 0.436;
  const uint16_t kTestMuzzleVelocity = 3100U;
  const double kTestZeroAngle = 6.11;
  constexpr double kMaxDifferenceMoa = 0.01;
  LobBuilder builder{};
  LobBuilderInit(&builder);
  LobBuilderBallisticCoefficientPsi(&builder, kTestBC);
  LobBuilderInitialVelocityFps(&builder, kTestMuzzleVelocity);
  LobBuilderZeroAngleMOA(&builder, kTestZeroAngle);
  LobContext ctx{};
  LobBuilderBuild(&builder, &ctx);
  ASSERT_EQ(ctx.error, kLobErrorNone);
  LobBuilderDestroy(&builder);
  const std::array<uint32_t, 3> kRanges = {900U, 1800U, 3000U};
  std::array<LobOutput, 3> cheap{};
  ASSERT_EQ(LobSolveInverse(&ctx, kRanges.data(), cheap.data(), cheap.size()),
            cheap.size());
  std::array<LobOutput, 3> elr{};
  ASSERT_EQ(LobSolveInverseELR(&ctx, kRanges.data(), elr.data(), elr.size()),
            elr.size());
  for (size_t i = 0; i < kRanges.size(); ++i) {
    EXPECT_LE(std::fabs(cheap.at(i).elevation - elr.at(i).elevation),
              kMaxDifferenceMoa)
        << "range=" << kRanges.at(i);
  }
}

TEST(LobELRInverseTest, CheapInverseAgreesWithELRTo2000Yd) {
  const double kTestBC = 0.436;
  const uint16_t kTestMuzzleVelocity = 3100U;
  const double kTestZeroAngle = 6.11;
  constexpr double kMaxDifferenceMoa = 0.15;
  LobBuilder builder{};
  LobBuilderInit(&builder);
  LobBuilderBallisticCoefficientPsi(&builder, kTestBC);
  LobBuilderInitialVelocityFps(&builder, kTestMuzzleVelocity);
  LobBuilderZeroAngleMOA(&builder, kTestZeroAngle);
  LobContext ctx{};
  LobBuilderBuild(&builder, &ctx);
  ASSERT_EQ(ctx.error, kLobErrorNone);
  LobBuilderDestroy(&builder);
  constexpr size_t kNumRanges = 5;
  const std::array<uint32_t, kNumRanges> kRanges = {900U, 1800U, 3000U, 4500U,
                                                    6000U};
  std::array<LobOutput, kNumRanges> cheap{};
  ASSERT_EQ(LobSolveInverse(&ctx, kRanges.data(), cheap.data(), cheap.size()),
            cheap.size());
  std::array<LobOutput, kNumRanges> elr{};
  ASSERT_EQ(LobSolveInverseELR(&ctx, kRanges.data(), elr.data(), elr.size()),
            elr.size());
  for (size_t i = 0; i < kRanges.size(); ++i) {
    EXPECT_LE(std::fabs(cheap.at(i).elevation - elr.at(i).elevation),
              kMaxDifferenceMoa)
        << "range=" << kRanges.at(i);
  }
}

TEST(LobELRInverseTest, SolveInverseELRStopsWhenRefinementFails) {
  const double kTestBC = 0.436;
  const uint16_t kTestMuzzleVelocity = 3100U;
  const double kTestZeroAngle = 6.11;
  LobBuilder builder{};
  LobBuilderInit(&builder);
  LobBuilderBallisticCoefficientPsi(&builder, kTestBC);
  LobBuilderInitialVelocityFps(&builder, kTestMuzzleVelocity);
  LobBuilderZeroAngleMOA(&builder, kTestZeroAngle);
  LobContext ctx{};
  LobBuilderBuild(&builder, &ctx);
  ASSERT_EQ(ctx.error, kLobErrorNone);
  LobBuilderDestroy(&builder);
  // Forward flight reaches all five, so the cheap answer converts all five
  // while ELR refinement stops where the angle search fails.
  constexpr size_t kNumRanges = 5;
  constexpr size_t kNumRefined = 4;
  const std::array<uint32_t, kNumRanges> kRanges = {3000U, 6000U, 9000U, 12000U,
                                                    16500U};
  std::array<LobOutput, kNumRanges> cheap{};
  ASSERT_EQ(LobSolveInverse(&ctx, kRanges.data(), cheap.data(), cheap.size()),
            cheap.size());
  std::array<LobOutput, kNumRanges> elr{};
  EXPECT_EQ(LobSolveInverseELR(&ctx, kRanges.data(), elr.data(), elr.size()),
            kNumRefined);
  for (size_t i = 0; i < kNumRefined; ++i) {
    EXPECT_TRUE(std::isfinite(elr.at(i).elevation));
  }
}

TEST(LobELRInverseTest, SolveInverseELRStopsWhenFirstRangeRefinementFails) {
  constexpr double kTestBC = 0.436;
  constexpr uint16_t kTestMuzzleVelocity = 3100U;
  constexpr double kTestZeroAngle = 6.11;
  constexpr uint32_t kUnrefinableRangeFt = 16500U;

  const lob::Context kCtx = lob::Builder()
                                .BallisticCoefficientPsi(kTestBC)
                                .InitialVelocityFps(kTestMuzzleVelocity)
                                .ZeroAngleMOA(kTestZeroAngle)
                                .Build();
  ASSERT_EQ(kCtx.error, lob::ErrorT::kNone);

  lob::Output fwd{};
  ASSERT_EQ(lob::Solve(kCtx, kUnrefinableRangeFt, &fwd), 1U);
  ASSERT_EQ(fwd.range, kUnrefinableRangeFt);

  lob::Output cheap{};
  ASSERT_EQ(lob::SolveInverse(kCtx, kUnrefinableRangeFt, &cheap), 1U);

  lob::Output elr{};
  EXPECT_EQ(lob::SolveInverseELR(kCtx, kUnrefinableRangeFt, &elr), 0U);
}

TEST(LobELRInverseTest, SolveInverseELRStopsAtUnreachableRange) {
  const double kWeakBC = 0.05;
  const uint16_t kWeakVelocityFps = 500U;
  const double kWeakZeroAngleMoa = 6.11;
  const uint32_t kUnreachableRangeFt = 4000U;
  LobBuilder builder{};
  LobBuilderInit(&builder);
  LobBuilderBallisticCoefficientPsi(&builder, kWeakBC);
  LobBuilderInitialVelocityFps(&builder, kWeakVelocityFps);
  LobBuilderZeroAngleMOA(&builder, kWeakZeroAngleMoa);
  LobContext ctx{};
  LobBuilderBuild(&builder, &ctx);
  ASSERT_EQ(ctx.error, kLobErrorNone);
  LobBuilderDestroy(&builder);
  LobOutput out{};
  ASSERT_EQ(LobSolve(&ctx, &kUnreachableRangeFt, &out, 1U), 1U);
  ASSERT_LT(out.range, kUnreachableRangeFt);
  EXPECT_EQ(LobSolveInverseELR(&ctx, &kUnreachableRangeFt, &out, 1U), 0U);
}

TEST(LobELRInverseTest, SolveInverseELRStopsAtFirstUnreachableInArray) {
  const double kWeakBC = 0.05;
  const uint16_t kWeakVelocityFps = 500U;
  const double kWeakZeroAngleMoa = 6.11;
  LobBuilder builder{};
  LobBuilderInit(&builder);
  LobBuilderBallisticCoefficientPsi(&builder, kWeakBC);
  LobBuilderInitialVelocityFps(&builder, kWeakVelocityFps);
  LobBuilderZeroAngleMOA(&builder, kWeakZeroAngleMoa);
  LobContext ctx{};
  LobBuilderBuild(&builder, &ctx);
  ASSERT_EQ(ctx.error, kLobErrorNone);
  LobBuilderDestroy(&builder);
  const std::array<uint32_t, 3> kRanges = {300U, 900U, 4000U};
  std::array<LobOutput, 3> outs{};
  const size_t kSize =
      LobSolveInverseELR(&ctx, kRanges.data(), outs.data(), outs.size());
  EXPECT_EQ(kSize, 2U);
  EXPECT_TRUE(std::isfinite(outs.at(0).elevation));
  EXPECT_TRUE(std::isfinite(outs.at(1).elevation));
}

TEST(LobELRInverseTest, SolveInverseELRWrappersLinkAndSolve) {
  const lob::Context kCtx = lob::Builder()
                                .BallisticCoefficientPsi(0.436)
                                .InitialVelocityFps(3100U)
                                .ZeroAngleMOA(6.11)
                                .Build();
  ASSERT_EQ(kCtx.error, lob::ErrorT::kNone);
  const std::array<uint32_t, 2> kRanges = {900U, 1800U};
  std::array<lob::Output, 2> array_outs{};
  lob::Output pointer_out{};
  lob::Output single_out{};
  EXPECT_EQ(lob::SolveInverseELR(kCtx, kRanges.data(), &pointer_out, 1U), 1U);
  EXPECT_EQ(lob::SolveInverseELR(kCtx, kRanges, &array_outs), kRanges.size());
  EXPECT_EQ(lob::SolveInverseELR(kCtx, kRanges.at(0), &single_out), 1U);
}

TEST(LobELRInverseTest, SolveInverseELRStartsFromCheapInverseAndRefines) {
  const double kTestBC = 0.436;
  const uint16_t kTestMuzzleVelocity = 3100U;
  const double kTestZeroAngle = 6.11;
  LobBuilder builder{};
  LobBuilderInit(&builder);
  LobBuilderBallisticCoefficientPsi(&builder, kTestBC);
  LobBuilderInitialVelocityFps(&builder, kTestMuzzleVelocity);
  LobBuilderZeroAngleMOA(&builder, kTestZeroAngle);
  LobContext ctx{};
  LobBuilderBuild(&builder, &ctx);
  ASSERT_EQ(ctx.error, kLobErrorNone);
  LobBuilderDestroy(&builder);
  const std::array<uint32_t, 2> kRanges = {900U, 1800U};
  std::array<LobOutput, 2> cheap{};
  std::array<LobOutput, 2> elr{};
  ASSERT_EQ(LobSolveInverse(&ctx, kRanges.data(), cheap.data(), kRanges.size()),
            kRanges.size());
  ASSERT_EQ(
      LobSolveInverseELR(&ctx, kRanges.data(), elr.data(), kRanges.size()),
      kRanges.size());
  for (size_t i = 0; i < kRanges.size(); ++i) {
    // Cheap and ELR answers agree where the lapse correction is small;
    // the ELR-vs-iterative cross-check lives in solve_angle_test.cpp
    // (static-only, since it calls the internal angle solver directly).
    EXPECT_NEAR(cheap.at(i).elevation, elr.at(i).elevation, 0.1)
        << "range=" << kRanges.at(i);
  }
}

TEST_F(LobInverseTest, SolveInverseIgnoresDropThreshold) {
  const lob::Context kCtx = lob::Builder()
                                .BallisticCoefficientPsi(kTestBC)
                                .InitialVelocityFps(kTestMuzzleVelocity)
                                .ZeroAngleMOA(kTestZeroAngle)
                                .Build();
  ASSERT_EQ(kCtx.error, lob::ErrorT::kNone);
  const std::array<uint32_t, 1> kRanges = {7500U};
  std::array<lob::Output, 1> forward{};
  ASSERT_EQ(lob::Solve(kCtx, kRanges, &forward), kRanges.size());
  ASSERT_LT(forward.at(0).elevation, -1200.0);
  std::array<lob::Output, 1> inverse{};
  ASSERT_EQ(lob::SolveInverse(kCtx, kRanges, &inverse), kRanges.size());
  const lob::RadiansT kTheta =
      lob::RadiansT(lob::MoaT(kCtx.zero_angle + kCtx.aerodynamic_jump));
  const double kExpected =
      lob::MoaT(lob::FastInverseAngle(
                    kTheta, lob::FeetT(lob::InchT(forward.at(0).elevation)),
                    lob::FeetT(forward.at(0).range)) -
                kTheta)
          .Value();
  EXPECT_DOUBLE_EQ(inverse.at(0).elevation, kExpected);
}

TEST_F(LobInverseTest, SolveInverseZeroRangeReturnsZeroAdjustment) {
  const std::array<uint32_t, 2> kRanges = {0U, kRangeYd300};
  std::array<lob::Output, 2> outs{};
  const size_t kSize = lob::SolveInverse(context, kRanges, &outs);
  EXPECT_EQ(kSize, 2U);
  EXPECT_DOUBLE_EQ(outs[0].elevation, 0.0);
  EXPECT_DOUBLE_EQ(outs[0].deflection, 0.0);
  EXPECT_TRUE(std::isfinite(outs[1].elevation));
}

TEST_F(LobInverseTest, SolveInverseStopsAtUnreachableRange) {
  const lob::Context kWeak = lob::Builder()
                                 .BallisticCoefficientPsi(0.05)
                                 .InitialVelocityFps(500U)
                                 .ZeroAngleMOA(kTestZeroAngle)
                                 .Build();
  ASSERT_EQ(kWeak.error, lob::ErrorT::kNone);
  const uint32_t kRange = 4000U;
  lob::Output out{};
  ASSERT_EQ(lob::Solve(kWeak, kRange, &out), 1U);
  ASSERT_LT(out.range, kRange);
  EXPECT_EQ(lob::SolveInverse(kWeak, kRange, &out), 0U);
}

TEST_F(LobInverseTest, SolveInverseStopsAtFirstUnreachableInArray) {
  const lob::Context kWeak = lob::Builder()
                                 .BallisticCoefficientPsi(0.05)
                                 .InitialVelocityFps(500U)
                                 .ZeroAngleMOA(kTestZeroAngle)
                                 .Build();
  ASSERT_EQ(kWeak.error, lob::ErrorT::kNone);
  const std::array<uint32_t, 3> kRanges = {300U, 900U, 4000U};
  std::array<lob::Output, 3> outs{};
  const size_t kSize = lob::SolveInverse(kWeak, kRanges, &outs);
  EXPECT_EQ(kSize, 2U);
  EXPECT_TRUE(std::isfinite(outs[0].elevation));
  EXPECT_TRUE(std::isfinite(outs[1].elevation));
}

TEST_F(LobInverseTest, SolveInverseMatchesGeometricWarpWithJump) {
  const lob::Context kCtx = lob::Builder()
                                .BallisticCoefficientPsi(kTestBC)
                                .InitialVelocityFps(kTestMuzzleVelocity)
                                .ZeroAngleMOA(kTestZeroAngle)
                                .DiameterInch(0.308)
                                .LengthInch(1.215)
                                .MassGrains(168.0)
                                .TwistInchesPerTurn(10.0)
                                .WindHeading(lob::ClockAngleT::kIII)
                                .WindSpeedMph(10.0)
                                .Build();
  ASSERT_EQ(kCtx.error, lob::ErrorT::kNone);
  ASSERT_NE(kCtx.aerodynamic_jump, 0.0);
  const uint32_t kRangeFt = 4500U;
  lob::Output forward{};
  ASSERT_EQ(lob::Solve(kCtx, kRangeFt, &forward), 1U);
  lob::Output inverse{};
  ASSERT_EQ(lob::SolveInverse(kCtx, kRangeFt, &inverse), 1U);
  const lob::RadiansT kTheta =
      lob::RadiansT(lob::MoaT(kCtx.zero_angle + kCtx.aerodynamic_jump));
  const double kExpected =
      lob::MoaT(lob::FastInverseAngle(kTheta,
                                      lob::FeetT(lob::InchT(forward.elevation)),
                                      lob::FeetT(forward.range)) -
                kTheta)
          .Value();
  EXPECT_DOUBLE_EQ(inverse.elevation, kExpected);
}

namespace {

void ExpectInverseZeroRowOnly(const lob::Context& ctx, const uint32_t* pranges,
                              size_t count, bool elr) {
  std::array<lob::Output, 2> outs{};
  const size_t kSolved =
      elr ? lob::SolveInverseELR(ctx, pranges, outs.data(), count)
          : lob::SolveInverse(ctx, pranges, outs.data(), count);
  ASSERT_EQ(kSolved, 1U);
  EXPECT_EQ(outs[0].range, 0U);
  EXPECT_DOUBLE_EQ(outs[0].elevation, 0.0);
  EXPECT_DOUBLE_EQ(outs[0].deflection, 0.0);
}

void ExpectInverseStopsAtLaunch(const lob::Context& ctx, uint32_t range_a,
                                uint32_t range_b) {
  ASSERT_EQ(ctx.error, lob::ErrorT::kNone);
  const std::array<uint32_t, 2> kNonZero = {range_a, range_b};
  const std::array<uint32_t, 2> kZeroThenPositive = {0U, range_a};
  const std::array<uint32_t, 1> kZeroOnly = {0U};

  std::array<lob::Output, 2> outs{};
  EXPECT_EQ(lob::SolveInverse(ctx, kNonZero, &outs), 0U);
  EXPECT_EQ(lob::SolveInverseELR(ctx, kNonZero, &outs), 0U);

  for (const bool kElr : {false, true}) {
    ExpectInverseZeroRowOnly(ctx, kZeroThenPositive.data(),
                             kZeroThenPositive.size(), kElr);
    ExpectInverseZeroRowOnly(ctx, kZeroOnly.data(), kZeroOnly.size(), kElr);
  }
}

void ExpectSingleElrMatchesBatch(const lob::Context& ctx, uint32_t range_ft,
                                 double batch_elevation, double tol_moa) {
  lob::Output single{};
  ASSERT_EQ(lob::SolveInverseELR(ctx, range_ft, &single), 1U);
  EXPECT_NEAR(batch_elevation, single.elevation, tol_moa)
      << "range=" << range_ft;
}

}  // namespace

TEST_F(LobInverseTest, SolveInverseAndELRStopWhenMinimumThresholdMetAtLaunch) {
  const uint16_t kMuzzleVelocity = 2700U;
  const double kMassGrains = 168.0;

  const std::array<lob::Context, 4> kContexts = {
      lob::Builder()
          .BallisticCoefficientPsi(kTestBC)
          .InitialVelocityFps(kMuzzleVelocity)
          .ZeroAngleMOA(kTestZeroAngle)
          .MinimumSpeed(kMuzzleVelocity)
          .Build(),
      lob::Builder()
          .BallisticCoefficientPsi(kTestBC)
          .InitialVelocityFps(kMuzzleVelocity)
          .ZeroAngleMOA(kTestZeroAngle)
          .MinimumSpeed(static_cast<uint16_t>(3200U))
          .Build(),
      lob::Builder()
          .BallisticCoefficientPsi(kTestBC)
          .InitialVelocityFps(kMuzzleVelocity)
          .MassGrains(kMassGrains)
          .ZeroAngleMOA(kTestZeroAngle)
          .MinimumEnergy(static_cast<uint16_t>(5000U))
          .Build(),
      lob::Builder()
          .BallisticCoefficientPsi(kTestBC)
          .InitialVelocityFps(kMuzzleVelocity)
          .ZeroAngleMOA(kTestZeroAngle)
          .MaximumTime(0.0)
          .Build(),
  };

  for (const lob::Context& ctx : kContexts) {
    ExpectInverseStopsAtLaunch(ctx, kRangeYd100, kRangeYd300);
  }
}

TEST(LobELRInverseTest, ContinuationTableMatchesIndependentPerRangeSolves) {
  constexpr double kTestBC = 0.436;
  constexpr uint16_t kTestMuzzleVelocity = 3100U;
  constexpr double kTestZeroAngle = 6.11;
  constexpr double kAngleTolMoa = 0.01;
  const lob::Context kCtx = lob::Builder()
                                .BallisticCoefficientPsi(kTestBC)
                                .InitialVelocityFps(kTestMuzzleVelocity)
                                .ZeroAngleMOA(kTestZeroAngle)
                                .Build();
  ASSERT_EQ(kCtx.error, lob::ErrorT::kNone);

  constexpr size_t kNumRanges = 9;
  const std::array<uint32_t, kNumRanges> kRanges = {
      900U, 1800U, 3000U, 4500U, 6000U, 7500U, 9000U, 10500U, 12000U};
  std::array<lob::Output, kNumRanges> batch{};
  ASSERT_EQ(lob::SolveInverseELR(kCtx, kRanges, &batch), kNumRanges);

  for (size_t i = 0; i < kNumRanges; ++i) {
    ExpectSingleElrMatchesBatch(kCtx, kRanges.at(i), batch.at(i).elevation,
                                kAngleTolMoa);
  }
}

TEST(LobELRInverseTest, SparseNonUniformTableMatchesIndependentSolves) {
  constexpr double kTestBC = 0.436;
  constexpr uint16_t kTestMuzzleVelocity = 3100U;
  constexpr double kTestZeroAngle = 6.11;
  constexpr double kAngleTolMoa = 0.01;
  const lob::Context kCtx = lob::Builder()
                                .BallisticCoefficientPsi(kTestBC)
                                .InitialVelocityFps(kTestMuzzleVelocity)
                                .ZeroAngleMOA(kTestZeroAngle)
                                .Build();
  ASSERT_EQ(kCtx.error, lob::ErrorT::kNone);

  const std::array<uint32_t, 2> kTwoPointGap = {30U, 6000U};
  std::array<lob::Output, 2> two_out{};
  ASSERT_EQ(lob::SolveInverseELR(kCtx, kTwoPointGap, &two_out), 2U);
  ExpectSingleElrMatchesBatch(kCtx, kTwoPointGap.at(1), two_out.at(1).elevation,
                              kAngleTolMoa);

  const std::array<uint32_t, 3> kThreePointGap = {100U, 200U, 12000U};
  std::array<lob::Output, 3> three_out{};
  EXPECT_EQ(lob::SolveInverseELR(kCtx, kThreePointGap, &three_out), 3U);
  ExpectSingleElrMatchesBatch(kCtx, kThreePointGap.at(2),
                              three_out.at(2).elevation, kAngleTolMoa);
}

TEST_F(LobInverseTest, SolveInverseDoesNotClassifyRoundedTerminalRowAsReached) {
  constexpr uint32_t kTargetRangeFt = 300U;
  constexpr uint32_t kBeforeTargetFt = 299U;
  constexpr double kFracToBeforeTarget = 0.7;
  lob::Output r299{};
  lob::Output r300{};
  ASSERT_EQ(lob::Solve(context, kBeforeTargetFt, &r299), 1U);
  ASSERT_EQ(lob::Solve(context, kTargetRangeFt, &r300), 1U);

  const double kCutoffTimeSec =
      r299.time_of_flight +
      (kFracToBeforeTarget * (r300.time_of_flight - r299.time_of_flight));
  const lob::Context kShortCtx = lob::Builder()
                                     .BallisticCoefficientPsi(kTestBC)
                                     .InitialVelocityFps(kTestMuzzleVelocity)
                                     .ZeroAngleMOA(kTestZeroAngle)
                                     .MaximumTime(kCutoffTimeSec)
                                     .Build();
  ASSERT_EQ(kShortCtx.error, lob::ErrorT::kNone);

  lob::Output fwd{};
  ASSERT_EQ(lob::Solve(kShortCtx, kTargetRangeFt, &fwd), 1U);
  ASSERT_EQ(fwd.range, kTargetRangeFt);

  lob::Output inv{};
  EXPECT_EQ(lob::SolveInverse(kShortCtx, kTargetRangeFt, &inv), 0U);
}

namespace {

void ExpectElrArrivalMatchesForwardShot(const lob::Context& ctx,
                                        uint32_t range_ft,
                                        const lob::Output& inv_out) {
  constexpr double kVelTolFps = 0.05;
  constexpr double kMachTol = 0.0001;
  constexpr double kTofTolSec = 0.0002;
  constexpr double kDeflTolMoa = 0.01;
  lob::Context fired = ctx;
  fired.zero_angle = ctx.zero_angle + inv_out.elevation;
  lob::Output fwd{};
  ASSERT_EQ(lob::SolveELR(fired, range_ft, &fwd), 1U);
  const double kExpectedDeflMoa =
      LobInchToMoa(-fwd.deflection, static_cast<double>(range_ft));
  EXPECT_NEAR(inv_out.deflection, kExpectedDeflMoa, kDeflTolMoa)
      << "range=" << range_ft;
  EXPECT_NEAR(inv_out.velocity, fwd.velocity, kVelTolFps)
      << "range=" << range_ft;
  EXPECT_NEAR(inv_out.velocity / lob::ContextSpeedOfSoundFps(ctx),
              fwd.velocity / lob::ContextSpeedOfSoundFps(fired), kMachTol)
      << "range=" << range_ft;
  EXPECT_NEAR(inv_out.time_of_flight, fwd.time_of_flight, kTofTolSec)
      << "range=" << range_ft;
  EXPECT_LE(std::abs(static_cast<int64_t>(inv_out.energy) -
                     static_cast<int64_t>(fwd.energy)),
            1)
      << "range=" << range_ft;
}

}  // namespace

TEST(LobELRInverseTest, ContinuationTableArrivalMatchesForwardElrShot) {
  constexpr double kTestBC = 0.436;
  constexpr double kTestMuzzleVelocity = 3100.0;
  constexpr double kMassGrains = 300.0;
  constexpr double kTestZeroAngle = 6.11;
  const lob::Context kCtx = lob::Builder()
                                .BallisticCoefficientPsi(kTestBC)
                                .InitialVelocityFps(kTestMuzzleVelocity)
                                .MassGrains(kMassGrains)
                                .ZeroAngleMOA(kTestZeroAngle)
                                .Build();
  ASSERT_EQ(kCtx.error, lob::ErrorT::kNone);

  constexpr size_t kNumRanges = 9;
  const std::array<uint32_t, kNumRanges> kRanges = {
      900U, 1800U, 3000U, 4500U, 6000U, 7500U, 9000U, 10500U, 12000U};
  std::array<lob::Output, kNumRanges> batch{};
  ASSERT_EQ(lob::SolveInverseELR(kCtx, kRanges, &batch), kNumRanges);

  for (size_t i = 0; i < kNumRanges; ++i) {
    ExpectElrArrivalMatchesForwardShot(kCtx, kRanges.at(i), batch.at(i));
  }
}

TEST(LobELRInverseTest, UphillWindShearCoriolisSpinMatchesForwardElrShot) {
  constexpr double kTestBC = 0.436;
  constexpr double kVelocityFps = 3100.0;
  constexpr double kDiameterInch = 0.338;
  constexpr double kLengthInch = 1.5;
  constexpr double kMassGrains = 300.0;
  constexpr double kTwistIn = 9.5;
  constexpr double kZeroAngleMoa = 6.11;
  constexpr double kRangeAngleDeg = 15.0;
  constexpr double kWindHeadingDeg = 90.0;
  constexpr double kWindSpeedMph = 15.0;
  constexpr double kWindShear = 0.2;
  constexpr double kLatitudeDeg = 45.0;
  constexpr double kAzimuthDeg = 90.0;
  const lob::Context kCtx = lob::Builder()
                                .BallisticCoefficientPsi(kTestBC)
                                .InitialVelocityFps(kVelocityFps)
                                .DiameterInch(kDiameterInch)
                                .LengthInch(kLengthInch)
                                .MassGrains(kMassGrains)
                                .TwistInchesPerTurn(kTwistIn)
                                .ZeroAngleMOA(kZeroAngleMoa)
                                .RangeAngleDeg(kRangeAngleDeg)
                                .WindHeadingDeg(kWindHeadingDeg)
                                .WindSpeedMph(kWindSpeedMph)
                                .WindShearExponent(kWindShear)
                                .LatitudeDeg(kLatitudeDeg)
                                .AzimuthDeg(kAzimuthDeg)
                                .Build();
  ASSERT_EQ(kCtx.error, lob::ErrorT::kNone);
  ASSERT_TRUE(std::isnan(kCtx.spindrift_factor));

  constexpr size_t kNumUphillRanges = 5;
  const std::array<uint32_t, kNumUphillRanges> kRanges = {0U, 900U, 3300U,
                                                          6000U, 9000U};
  std::array<lob::Output, kNumUphillRanges> batch{};
  ASSERT_EQ(lob::SolveInverseELR(kCtx, kRanges, &batch), kRanges.size());
  EXPECT_DOUBLE_EQ(batch.at(0).elevation, 0.0);
  EXPECT_DOUBLE_EQ(batch.at(0).deflection, 0.0);

  for (size_t i = 1; i < kNumUphillRanges; ++i) {
    ExpectElrArrivalMatchesForwardShot(kCtx, kRanges.at(i), batch.at(i));
  }
}

TEST(LobELRInverseTest, BoatrightSpinDriftActiveInSolveInverseELR) {
  constexpr double kTestBC = 0.425;
  constexpr double kDiameterInch = 0.308;
  constexpr double kMeplatInch = 0.065;
  constexpr double kBaseInch = 0.242;
  constexpr double kLengthInch = 1.215;
  constexpr double kNoseInch = 0.690;
  constexpr double kTailInch = 0.140;
  constexpr double kOgiveRtR = 0.90;
  constexpr double kMassGrains = 168.0;
  constexpr double kTwistIn = 10.0;
  constexpr double kOpticHeightIn = 2.5;
  constexpr double kVelocityFps = 2700.0;
  constexpr double kZeroAngleMoa = 5.0;
  const lob::Context kCtx = lob::Builder()
                                .BallisticCoefficientPsi(kTestBC)
                                .BCDragFunction(lob::DragFunctionT::kG7)
                                .DiameterInch(kDiameterInch)
                                .MeplatDiameterInch(kMeplatInch)
                                .BaseDiameterInch(kBaseInch)
                                .LengthInch(kLengthInch)
                                .NoseLengthInch(kNoseInch)
                                .TailLengthInch(kTailInch)
                                .OgiveRtR(kOgiveRtR)
                                .MassGrains(kMassGrains)
                                .TwistInchesPerTurn(kTwistIn)
                                .OpticHeightInches(kOpticHeightIn)
                                .InitialVelocityFps(kVelocityFps)
                                .ZeroAngleMOA(kZeroAngleMoa)
                                .Build();
  ASSERT_EQ(kCtx.error, lob::ErrorT::kNone);
  ASSERT_FALSE(std::isnan(kCtx.spindrift_factor));
  ASSERT_GT(kCtx.spindrift_factor, 0.0);

  constexpr size_t kNumRanges = 3;
  const std::array<uint32_t, kNumRanges> kRanges = {900U, 1800U, 3000U};
  std::array<lob::Output, kNumRanges> outs{};
  ASSERT_EQ(lob::SolveInverseELR(kCtx, kRanges, &outs), kRanges.size());
  EXPECT_LT(outs.at(2).deflection, 0.0);
  EXPECT_LT(outs.at(2).deflection, outs.at(1).deflection);
  for (size_t i = 0; i < kNumRanges; i++) {
    ExpectElrArrivalMatchesForwardShot(kCtx, kRanges.at(i), outs.at(i));
  }
}

TEST(LobELRInverseTest, BoatrightSpinDriftAccountsForZeroAzimuth) {
  constexpr double kTestBC = 0.425;
  constexpr double kDiameterInch = 0.308;
  constexpr double kMeplatInch = 0.065;
  constexpr double kBaseInch = 0.242;
  constexpr double kLengthInch = 1.215;
  constexpr double kNoseInch = 0.690;
  constexpr double kTailInch = 0.140;
  constexpr double kOgiveRtR = 0.90;
  constexpr double kMassGrains = 168.0;
  constexpr double kTwistIn = 10.0;
  constexpr double kOpticHeightIn = 2.5;
  constexpr double kVelocityFps = 2700.0;
  constexpr double kZeroAngleMoa = 5.0;
  constexpr double kZeroAzimuthMoa = 1800.0;
  const lob::Context kBaseCtx = lob::Builder()
                                    .BallisticCoefficientPsi(kTestBC)
                                    .BCDragFunction(lob::DragFunctionT::kG7)
                                    .MassGrains(kMassGrains)
                                    .OpticHeightInches(kOpticHeightIn)
                                    .InitialVelocityFps(kVelocityFps)
                                    .ZeroAngleMOA(kZeroAngleMoa)
                                    .ZeroAzimuthMOA(kZeroAzimuthMoa)
                                    .Build();
  const lob::Context kSpinCtx = lob::Builder()
                                    .BallisticCoefficientPsi(kTestBC)
                                    .BCDragFunction(lob::DragFunctionT::kG7)
                                    .DiameterInch(kDiameterInch)
                                    .MeplatDiameterInch(kMeplatInch)
                                    .BaseDiameterInch(kBaseInch)
                                    .LengthInch(kLengthInch)
                                    .NoseLengthInch(kNoseInch)
                                    .TailLengthInch(kTailInch)
                                    .OgiveRtR(kOgiveRtR)
                                    .MassGrains(kMassGrains)
                                    .TwistInchesPerTurn(kTwistIn)
                                    .OpticHeightInches(kOpticHeightIn)
                                    .InitialVelocityFps(kVelocityFps)
                                    .ZeroAngleMOA(kZeroAngleMoa)
                                    .ZeroAzimuthMOA(kZeroAzimuthMoa)
                                    .Build();
  ASSERT_EQ(kBaseCtx.error, lob::ErrorT::kNone);
  ASSERT_EQ(kSpinCtx.error, lob::ErrorT::kNone);
  ASSERT_TRUE(std::isnan(kBaseCtx.spindrift_factor));
  ASSERT_FALSE(std::isnan(kSpinCtx.spindrift_factor));
  ASSERT_GT(kSpinCtx.spindrift_factor, 0.0);

  constexpr uint32_t kRangeFt = 3000U;
  lob::Output base_out{};
  lob::Output spin_out{};
  ASSERT_EQ(lob::SolveInverseELR(kBaseCtx, &kRangeFt, &base_out, 1U), 1U);
  ASSERT_EQ(lob::SolveInverseELR(kSpinCtx, &kRangeFt, &spin_out, 1U), 1U);

  const double kLaunchTheta =
      lob::RadiansT(lob::MoaT(kSpinCtx.zero_angle + spin_out.elevation +
                              kSpinCtx.aerodynamic_jump))
          .Value();
  const double kPhi = lob::RadiansT(lob::MoaT(kSpinCtx.zero_azimuth)).Value();
  const double kExpectedDropIn =
      lob::InchT(
          lob::FeetT((static_cast<double>(kRangeFt) * std::tan(kLaunchTheta)) /
                     std::cos(kPhi)) -
          lob::FeetT(kSpinCtx.optic_height))
          .Value();
  const double kExpectedSpinMoa =
      LobInchToMoa(kSpinCtx.spindrift_factor * kExpectedDropIn,
                   static_cast<double>(kRangeFt));
  const double kActualSpinMoa = base_out.deflection - spin_out.deflection;
  EXPECT_NEAR(kActualSpinMoa, kExpectedSpinMoa, 1.0e-3);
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
