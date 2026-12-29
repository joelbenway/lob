// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#include "eng_units.hpp"
#include "lob/lob.hpp"
#include "testing.hpp"

namespace tests {

constexpr double kTestBcPsi = 0.372;
constexpr double kTestDiameterIn = 0.224;
constexpr double kTestMassGrains = 77.0;
constexpr uint16_t kTestVelocityFps = 2720;
constexpr double kTestZeroAngleMoa = 4.78;
constexpr double kTestOpticHeightIn = 2.5;
constexpr double kMuzzleWindMph = 5.0;
constexpr double kCrosswindHeadingDeg = 90.0;
constexpr double kTailwindHeadingDeg = 0.0;
constexpr double kWindSpeedMph = 10.0;
constexpr double kLightWindSpeedMph = 5.0;
constexpr double kTestShearExponent = 0.25;
constexpr double kWindReferenceHeightFt = 1.0;
constexpr double kInclineDeg = 15.0;

struct WindProfileBuildFixture : public testing::Test {
  lob::Builder builder;
  static lob::Builder ConfiguredBuilder() {
    lob::Builder configured;
    configured.BallisticCoefficientPsi(kTestBcPsi)
        .BCDragFunction(lob::DragFunctionT::kG1)
        .DiameterInch(kTestDiameterIn)
        .MassGrains(kTestMassGrains)
        .InitialVelocityFps(kTestVelocityFps)
        .ZeroAngleMOA(kTestZeroAngleMoa)
        .OpticHeightInches(kTestOpticHeightIn);
    return configured;
  }
  void SetUp() override { builder = ConfiguredBuilder(); }
};

const std::array<lob::WindPoint, 2> kTwoPoint = {{
    {0.0, kCrosswindHeadingDeg, kMuzzleWindMph,
     std::numeric_limits<double>::quiet_NaN()},
    {1500.0, kCrosswindHeadingDeg, 10.0,
     std::numeric_limits<double>::quiet_NaN()},
}};

namespace {

void ExpectSameSolution(const lob::Context& a, const lob::Context& b) {
  const std::array<uint32_t, 3> kRanges = {900, 1800, 2700};
  std::array<lob::Output, 3> a_outs{};
  std::array<lob::Output, 3> b_outs{};
  ASSERT_EQ(lob::Solve(a, kRanges, &a_outs), kRanges.size());
  ASSERT_EQ(lob::Solve(b, kRanges, &b_outs), kRanges.size());
  for (size_t i = 0; i < kRanges.size(); ++i) {
    EXPECT_DOUBLE_EQ(a_outs.at(i).deflection, b_outs.at(i).deflection);
    EXPECT_DOUBLE_EQ(a_outs.at(i).elevation, b_outs.at(i).elevation);
  }
}

void ExpectMaxPointsNodesMatch(const lob::Context& ctx, double step_ft,
                               double speed_step_mph) {
  for (size_t i = 0; i < lob::kLobWindPoints; ++i) {
    EXPECT_EQ(ctx.wind_nodes.at(i).range_ft,
              static_cast<uint32_t>(i * static_cast<size_t>(step_ft)));
    EXPECT_DOUBLE_EQ(
        ctx.wind_nodes.at(i).z_fps,
        lob::FpsT(lob::MphT(static_cast<double>(i + 1U) * speed_step_mph))
            .Value());
  }
}

}  // namespace

TEST_F(WindProfileBuildFixture, CopiesProfileAndSetsCount) {
  const lob::Context kCtx = builder.WindProfileHeading(kTwoPoint).Build();
  EXPECT_EQ(kCtx.error, lob::ErrorT::kNone);
  EXPECT_EQ(kCtx.wind_count, 2U);
  EXPECT_DOUBLE_EQ(kCtx.wind_nodes.at(0).x_fps, 0.0);
  EXPECT_DOUBLE_EQ(kCtx.wind_nodes.at(0).z_fps,
                   lob::FpsT(lob::MphT(kMuzzleWindMph)).Value());
  EXPECT_EQ(kCtx.wind_nodes.at(1).range_ft, 1500U);
  EXPECT_DOUBLE_EQ(kCtx.wind_nodes.at(1).z_fps,
                   lob::FpsT(lob::MphT(10.0)).Value());
  EXPECT_DOUBLE_EQ(kCtx.wind_nodes.at(0).y_fps, 0.0);
}

TEST_F(WindProfileBuildFixture, SinglePointEqualsUniform) {
  const std::array<lob::WindPoint, 1> kOne = {{
      {0.0, kCrosswindHeadingDeg, kMuzzleWindMph,
       std::numeric_limits<double>::quiet_NaN()},
  }};
  const lob::Context kProfile = builder.WindProfileHeading(kOne).Build();
  lob::Builder plain = ConfiguredBuilder();
  plain.WindHeadingDeg(kCrosswindHeadingDeg).WindSpeedMph(kMuzzleWindMph);
  const lob::Context kUniform = plain.Build();
  EXPECT_DOUBLE_EQ(kProfile.wind_nodes.at(0).x_fps,
                   kUniform.wind_nodes.at(0).x_fps);
  EXPECT_DOUBLE_EQ(kProfile.wind_nodes.at(0).z_fps,
                   kUniform.wind_nodes.at(0).z_fps);
  EXPECT_EQ(kProfile.wind_count, 1U);
}

TEST_F(WindProfileBuildFixture, RejectsTooLong) {
  std::array<lob::WindPoint, lob::kLobWindPoints + 1> many{};
  many.at(0).range_ft = 0.0;
  for (size_t i = 1; i <= lob::kLobWindPoints; ++i) {
    many.at(i).range_ft = 100.0 * static_cast<double>(i);
    many.at(i).speed_mph = 1.0;
  }
  EXPECT_EQ(builder.WindProfileHeading(many).Build().error,
            lob::ErrorT::kWindProfileTooLong);
}

TEST_F(WindProfileBuildFixture, RejectsNonMonotonic) {
  const std::array<lob::WindPoint, 3> kBad = {{
      {0.0, kCrosswindHeadingDeg, 1.0,
       std::numeric_limits<double>::quiet_NaN()},
      {1500.0, kCrosswindHeadingDeg, 2.0,
       std::numeric_limits<double>::quiet_NaN()},
      {1500.0, kCrosswindHeadingDeg, 3.0,
       std::numeric_limits<double>::quiet_NaN()},
  }};
  EXPECT_EQ(builder.WindProfileHeading(kBad).Build().error,
            lob::ErrorT::kWindProfileNotMonotonic);
}

TEST_F(WindProfileBuildFixture, RejectsNonzeroFirstRange) {
  const std::array<lob::WindPoint, 2> kBad = {{
      {100.0, kCrosswindHeadingDeg, 1.0,
       std::numeric_limits<double>::quiet_NaN()},
      {1500.0, kCrosswindHeadingDeg, 2.0,
       std::numeric_limits<double>::quiet_NaN()},
  }};
  EXPECT_EQ(builder.WindProfileHeading(kBad).Build().error,
            lob::ErrorT::kWindProfileNotMonotonic);
}

TEST_F(WindProfileBuildFixture, RejectsEmptyProfile) {
  EXPECT_EQ(builder.WindProfileHeading(kTwoPoint.data(), 0).Build().error,
            lob::ErrorT::kWindProfileInvalid);
}

TEST_F(WindProfileBuildFixture, LastWindCallWinsBothDirections) {
  const lob::Context kProfileLast = builder.WindHeading(lob::ClockAngleT::kIII)
                                        .WindSpeedMph(kLightWindSpeedMph)
                                        .WindProfileHeading(kTwoPoint)
                                        .Build();
  EXPECT_EQ(kProfileLast.wind_count, 2U);
  lob::Builder other = ConfiguredBuilder();
  other.WindProfileHeading(kTwoPoint)
      .WindHeading(lob::ClockAngleT::kIII)
      .WindSpeedMph(kLightWindSpeedMph);
  const lob::Context kUniformLast = other.Build();
  EXPECT_EQ(kUniformLast.wind_count, 1U);
  EXPECT_GT(kUniformLast.wind_nodes.at(0).z_fps, 0.0);
}

TEST_F(WindProfileBuildFixture, NormalizesHighMeasurementToReference) {
  const double kHeightFactor =
      std::pow(kWindReferenceHeightFt / 50.0, kTestShearExponent);
  const std::array<lob::WindPoint, 2> kPts = {{
      {0.0, kCrosswindHeadingDeg, kMuzzleWindMph, 1.0},
      {1500.0, kCrosswindHeadingDeg, 10.0, 50.0},
  }};
  const lob::Context kCtx = builder.WindProfileHeading(kPts)
                                .WindShearExponent(kTestShearExponent)
                                .Build();
  EXPECT_EQ(kCtx.error, lob::ErrorT::kNone);
  EXPECT_NEAR(kCtx.wind_nodes.at(1).z_fps,
              lob::FpsT(lob::MphT(10.0)).Value() * kHeightFactor, 1E-9);
  EXPECT_EQ(kCtx.wind_nodes.at(1).range_ft, 1500U);
}

TEST_F(WindProfileBuildFixture, ZeroShearExponentStoresVerbatim) {
  const std::array<lob::WindPoint, 2> kPts = {{
      {0.0, kCrosswindHeadingDeg, kMuzzleWindMph, 50.0},
      {1500.0, kCrosswindHeadingDeg, 10.0, 50.0},
  }};
  const lob::Context kCtx =
      builder.WindProfileHeading(kPts).WindShearExponent(0.0).Build();
  EXPECT_EQ(kCtx.error, lob::ErrorT::kNone);
  EXPECT_DOUBLE_EQ(kCtx.wind_nodes.at(1).z_fps,
                   lob::FpsT(lob::MphT(10.0)).Value());
}

TEST_F(WindProfileBuildFixture, DefaultShearExponentDisablesScaling) {
  const lob::Context kCtx = builder.WindHeading(lob::ClockAngleT::kIII)
                                .WindSpeedMph(kLightWindSpeedMph)
                                .Build();
  ASSERT_EQ(kCtx.error, lob::ErrorT::kNone);
  EXPECT_DOUBLE_EQ(kCtx.wind_shear_exponent, 0.0);
}

TEST_F(WindProfileBuildFixture, RejectsBadShearConfig) {
  EXPECT_EQ(builder.WindShearExponent(-0.5).Build().error,
            lob::ErrorT::kWindProfileInvalid);
  EXPECT_EQ(builder.WindShearExponent(1.5).Build().error,
            lob::ErrorT::kWindProfileInvalid);
  EXPECT_EQ(builder.WindShearExponent(std::numeric_limits<double>::quiet_NaN())
                .Build()
                .error,
            lob::ErrorT::kWindProfileInvalid);
  const std::array<lob::WindPoint, 2> kLow = {{
      {0.0, kCrosswindHeadingDeg, kMuzzleWindMph, 1.0},
      {1500.0, kCrosswindHeadingDeg, 10.0, 0.0},
  }};
  lob::Builder b3 = ConfiguredBuilder();
  b3.WindProfileHeading(kLow);
  EXPECT_EQ(b3.Build().error, lob::ErrorT::kWindProfileInvalid);
}

TEST_F(WindProfileBuildFixture, RejectsNonFiniteProfileValues) {
  const double kNaN = std::numeric_limits<double>::quiet_NaN();
  const double kInfinity = std::numeric_limits<double>::infinity();
  const std::array<lob::WindPoint, 1> kNanRange = {
      {{kNaN, kCrosswindHeadingDeg, kMuzzleWindMph, kNaN}}};
  const std::array<lob::WindPoint, 1> kInfRange = {
      {{kInfinity, kCrosswindHeadingDeg, kMuzzleWindMph, kNaN}}};
  const std::array<lob::WindPoint, 1> kNanHeading = {
      {{0.0, kNaN, kMuzzleWindMph, kNaN}}};
  const std::array<lob::WindPoint, 1> kInfHeading = {
      {{0.0, kInfinity, kMuzzleWindMph, kNaN}}};
  const std::array<lob::WindPoint, 1> kNanSpeed = {
      {{0.0, kCrosswindHeadingDeg, kNaN, kNaN}}};
  const std::array<lob::WindPoint, 1> kInfSpeed = {
      {{0.0, kCrosswindHeadingDeg, kInfinity, kNaN}}};
  const std::array<lob::WindPoint, 1> kInfHeight = {
      {{0.0, kCrosswindHeadingDeg, kMuzzleWindMph, kInfinity}}};
  EXPECT_EQ(builder.WindProfileHeading(kNanRange).Build().error,
            lob::ErrorT::kWindProfileInvalid);
  EXPECT_EQ(builder.WindProfileHeading(kInfRange).Build().error,
            lob::ErrorT::kWindProfileInvalid);
  EXPECT_EQ(builder.WindProfileHeading(kNanHeading).Build().error,
            lob::ErrorT::kWindProfileInvalid);
  EXPECT_EQ(builder.WindProfileHeading(kInfHeading).Build().error,
            lob::ErrorT::kWindProfileInvalid);
  EXPECT_EQ(builder.WindProfileHeading(kNanSpeed).Build().error,
            lob::ErrorT::kWindProfileInvalid);
  EXPECT_EQ(builder.WindProfileHeading(kInfSpeed).Build().error,
            lob::ErrorT::kWindProfileInvalid);
  EXPECT_EQ(builder.WindProfileHeading(kInfHeight).Build().error,
            lob::ErrorT::kWindProfileInvalid);
}

TEST_F(WindProfileBuildFixture, MissingHeightsStoreVerbatim) {
  const lob::Context kProfileCtx =
      builder.WindProfileHeading(kTwoPoint).Build();
  ASSERT_EQ(kProfileCtx.error, lob::ErrorT::kNone);
  EXPECT_DOUBLE_EQ(kProfileCtx.wind_nodes.at(0).z_fps,
                   lob::FpsT(lob::MphT(kMuzzleWindMph)).Value());
  lob::Builder uniform = ConfiguredBuilder();
  uniform.WindHeadingDeg(kCrosswindHeadingDeg).WindSpeedMph(kMuzzleWindMph);
  const lob::Context kUniformCtx = uniform.Build();
  ASSERT_EQ(kUniformCtx.error, lob::ErrorT::kNone);
  EXPECT_DOUBLE_EQ(kProfileCtx.wind_nodes.at(0).x_fps,
                   kUniformCtx.wind_nodes.at(0).x_fps);
  EXPECT_DOUBLE_EQ(kProfileCtx.wind_nodes.at(0).z_fps,
                   kUniformCtx.wind_nodes.at(0).z_fps);
}

TEST_F(WindProfileBuildFixture, RejectsUnstorableValues) {
  const std::array<lob::WindPoint, 2> kFractional = {{
      {0.0, kCrosswindHeadingDeg, kMuzzleWindMph,
       std::numeric_limits<double>::quiet_NaN()},
      {1500.5, kCrosswindHeadingDeg, kMuzzleWindMph,
       std::numeric_limits<double>::quiet_NaN()},
  }};
  EXPECT_EQ(builder.WindProfileHeading(kFractional).Build().error,
            lob::ErrorT::kWindProfileInvalid);
  const std::array<lob::WindPoint, 2> kHugeRange = {{
      {0.0, kCrosswindHeadingDeg, kMuzzleWindMph,
       std::numeric_limits<double>::quiet_NaN()},
      {1e300, kCrosswindHeadingDeg, kMuzzleWindMph,
       std::numeric_limits<double>::quiet_NaN()},
  }};
  EXPECT_EQ(builder.WindProfileHeading(kHugeRange).Build().error,
            lob::ErrorT::kWindProfileInvalid);
}

TEST_F(WindProfileBuildFixture, InclineBakesPitchIntoNodes) {
  const std::array<lob::WindPoint, 2> kTailwind = {{
      {0.0, kTailwindHeadingDeg, kMuzzleWindMph,
       std::numeric_limits<double>::quiet_NaN()},
      {1500.0, kTailwindHeadingDeg, kMuzzleWindMph,
       std::numeric_limits<double>::quiet_NaN()},
  }};
  const double kTheta = lob::RadiansT(lob::DegreesT(kInclineDeg)).Value();
  const double kTailFps = lob::FpsT(lob::MphT(kMuzzleWindMph)).Value();
  const lob::Context kCtx =
      builder.WindProfileHeading(kTailwind).RangeAngleDeg(kInclineDeg).Build();
  ASSERT_EQ(kCtx.error, lob::ErrorT::kNone);
  EXPECT_NEAR(kCtx.wind_nodes.at(0).x_fps, kTailFps * std::cos(kTheta), 1E-9);
  EXPECT_NEAR(kCtx.wind_nodes.at(0).y_fps, -kTailFps * std::sin(kTheta), 1E-9);
  EXPECT_NEAR(kCtx.wind_nodes.at(0).z_fps, 0.0, 1E-9);
  // Guard against a vacuous test: the pitched values must differ decisively
  // from the unpitched inputs.
  EXPECT_GT(std::abs(kCtx.wind_nodes.at(0).y_fps), 1.0);
}

TEST_F(WindProfileBuildFixture, ProfileRefinementMatchesCoarseSolve) {
  const std::array<lob::WindPoint, 2> kCoarse = {{
      {0.0, kCrosswindHeadingDeg, 7.0,
       std::numeric_limits<double>::quiet_NaN()},
      {2000.0, kCrosswindHeadingDeg, 20.0,
       std::numeric_limits<double>::quiet_NaN()},
  }};
  const std::array<lob::WindPoint, 3> kFine = {{
      {0.0, kCrosswindHeadingDeg, 7.0,
       std::numeric_limits<double>::quiet_NaN()},
      {1000.0, kCrosswindHeadingDeg, 13.5,
       std::numeric_limits<double>::quiet_NaN()},
      {2000.0, kCrosswindHeadingDeg, 20.0,
       std::numeric_limits<double>::quiet_NaN()},
  }};
  const std::array<uint32_t, 4> kRanges = {500, 1000, 1500, 2000};
  std::array<lob::Output, 4> coarse_outs{};
  std::array<lob::Output, 4> fine_outs{};
  lob::Solve(builder.WindProfileHeading(kCoarse).Build(), kRanges,
             &coarse_outs);
  lob::Builder fb = ConfiguredBuilder();
  fb.WindProfileHeading(kFine);
  lob::Solve(fb.Build(), kRanges, &fine_outs);
  for (size_t i = 0; i < kRanges.size(); ++i) {
    EXPECT_NEAR(fine_outs.at(i).deflection, coarse_outs.at(i).deflection, 1e-6);
    EXPECT_NEAR(fine_outs.at(i).elevation, coarse_outs.at(i).elevation, 1e-6);
  }
}

TEST_F(WindProfileBuildFixture, ClampedTailMatchesExplicitExtension) {
  // Exact: the extension adds kT * 0.0 terms of the same value.
  const std::array<lob::WindPoint, 2> kShort = {{
      {0.0, kCrosswindHeadingDeg, 7.0,
       std::numeric_limits<double>::quiet_NaN()},
      {1500.0, kCrosswindHeadingDeg, 20.0,
       std::numeric_limits<double>::quiet_NaN()},
  }};
  const std::array<lob::WindPoint, 3> kLong = {{
      {0.0, kCrosswindHeadingDeg, 7.0,
       std::numeric_limits<double>::quiet_NaN()},
      {1500.0, kCrosswindHeadingDeg, 20.0,
       std::numeric_limits<double>::quiet_NaN()},
      {3000.0, kCrosswindHeadingDeg, 20.0,
       std::numeric_limits<double>::quiet_NaN()},
  }};
  constexpr size_t kSolutionLength = 6;
  const std::array<uint32_t, kSolutionLength> kRanges = {500,  1000, 1500,
                                                         2000, 2500, 3000};
  std::array<lob::Output, kSolutionLength> short_outs{};
  std::array<lob::Output, kSolutionLength> long_outs{};
  lob::Solve(builder.WindProfileHeading(kShort).Build(), kRanges, &short_outs);
  lob::Builder lb = ConfiguredBuilder();
  lb.WindProfileHeading(kLong);
  lob::Solve(lb.Build(), kRanges, &long_outs);
  for (size_t i = 0; i < kRanges.size(); ++i) {
    EXPECT_DOUBLE_EQ(long_outs.at(i).deflection, short_outs.at(i).deflection);
    EXPECT_DOUBLE_EQ(long_outs.at(i).elevation, short_outs.at(i).elevation);
  }
}

TEST_F(WindProfileBuildFixture, PiecewiseWindForwardSolution) {
  const std::array<lob::WindPoint, 3> kPts = {{
      {0.0, 90.0, 10.0, std::numeric_limits<double>::quiet_NaN()},
      {1500.0, 45.0, 15.0, std::numeric_limits<double>::quiet_NaN()},
      {3000.0, 135.0, 5.0, std::numeric_limits<double>::quiet_NaN()},
  }};
  constexpr lob::FpsT kVelocityError{1};
  constexpr lob::FtLbsT kEnergyError{5};
  constexpr lob::MoaT kMoaError{0.1};
  constexpr lob::InchT kInchError{0.1};
  constexpr lob::SecT kTimeOfFlightError{0.01};
  constexpr size_t kSolutionLength = 12;
  const auto kContext = builder.WindProfileHeading(kPts).Build();
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0, 150, 300, 600, 900, 1200, 1500, 1800, 2100, 2400, 2700, 3000};
  const std::vector<lob::Output> kExpected = {
      {0, 1265, 2720.00, -2.50, 0.00, 0.000},
      {150, 1151, 2594.93, -0.60, 0.23, 0.056},
      {300, 1046, 2473.43, 0.00, 0.95, 0.116},
      {600, 858, 2240.57, -3.20, 4.00, 0.243},
      {900, 698, 2020.95, -13.34, 9.50, 0.384},
      {1200, 563, 1815.46, -32.03, 17.87, 0.541},
      {1500, 452, 1625.97, -61.28, 29.58, 0.715},
      {1800, 362, 1454.82, -103.71, 45.04, 0.911},
      {2100, 291, 1304.81, -162.57, 64.19, 1.129},
      {2400, 238, 1180.53, -241.85, 86.65, 1.371},
      {2700, 201, 1085.03, -346.07, 111.76, 1.636},
      {3000, 176, 1013.73, -479.83, 138.71, 1.923}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(WindProfileBuildFixture, PiecewiseWindScaledForwardSolution) {
  const std::array<lob::WindPoint, 3> kPts = {{
      {0.0, 90.0, 10.0, 5.0},
      {1500.0, 45.0, 15.0, 50.0},
      {3000.0, 135.0, 5.0, 20.0},
  }};
  constexpr lob::FpsT kVelocityError{1};
  constexpr lob::FtLbsT kEnergyError{5};
  constexpr lob::MoaT kMoaError{0.1};
  constexpr lob::InchT kInchError{0.1};
  constexpr lob::SecT kTimeOfFlightError{0.01};
  constexpr size_t kSolutionLength = 12;
  const auto kContext = builder.WindProfileHeading(kPts)
                            .WindShearExponent(kTestShearExponent)
                            .Build();
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0, 150, 300, 600, 900, 1200, 1500, 1800, 2100, 2400, 2700, 3000};
  const std::vector<lob::Output> kExpected = {
      {0, 1265, 2720.00, -2.50, 0.00, 0.000},
      {150, 1151, 2594.89, -0.60, 0.15, 0.056},
      {300, 1046, 2473.29, 0.00, 0.63, 0.116},
      {600, 858, 2240.00, -3.20, 2.59, 0.243},
      {900, 697, 2019.65, -13.35, 5.89, 0.384},
      {1200, 562, 1813.08, -32.06, 10.60, 0.541},
      {1500, 450, 1622.12, -61.38, 16.76, 0.716},
      {1800, 359, 1449.58, -103.95, 24.38, 0.912},
      {2100, 288, 1298.87, -163.11, 33.43, 1.131},
      {2400, 236, 1174.83, -242.90, 43.80, 1.374},
      {2700, 200, 1080.54, -347.88, 55.25, 1.641},
      {3000, 175, 1010.83, -482.63, 67.49, 1.928}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(WindProfileBuildFixture, InclinedScaledGrowsDrift) {
  const std::array<lob::WindPoint, 2> kPts = {{
      {0.0, kCrosswindHeadingDeg, 10.0,
       std::numeric_limits<double>::quiet_NaN()},
      {3000.0, kCrosswindHeadingDeg, 10.0,
       std::numeric_limits<double>::quiet_NaN()},
  }};
  const std::array<uint32_t, 3> kRanges = {900, 1800, 3000};
  std::array<lob::Output, 3> plain_outs{};
  std::array<lob::Output, 3> scaled_outs{};
  lob::Builder pb = ConfiguredBuilder();
  pb.WindProfileHeading(kPts).WindShearExponent(0.0).RangeAngleDeg(kInclineDeg);
  lob::Solve(pb.Build(), kRanges, &plain_outs);
  lob::Builder sb = ConfiguredBuilder();
  sb.WindProfileHeading(kPts)
      .WindShearExponent(kTestShearExponent)
      .RangeAngleDeg(kInclineDeg);
  lob::Solve(sb.Build(), kRanges, &scaled_outs);
  for (size_t i = 0; i < kRanges.size(); ++i) {
    EXPECT_GT(scaled_outs.at(i).deflection, plain_outs.at(i).deflection);
  }
}

TEST_F(WindProfileBuildFixture, DownhillScaledSolveCompletes) {
  const std::array<uint32_t, 3> kRanges = {900, 1800, 3000};
  std::array<lob::Output, 3> outs{};
  lob::Builder db = ConfiguredBuilder();
  db.WindHeading(lob::ClockAngleT::kIII)
      .WindSpeedMph(kLightWindSpeedMph)
      .WindShearExponent(kTestShearExponent)
      .RangeAngleDeg(-kInclineDeg);
  const size_t kSolved = lob::Solve(db.Build(), kRanges, &outs);
  EXPECT_EQ(kSolved, kRanges.size());
  for (size_t i = 0; i < kSolved; ++i) {
    EXPECT_TRUE(std::isfinite(outs.at(i).deflection));
    EXPECT_GT(outs.at(i).deflection, 0.0);
  }
}

TEST_F(WindProfileBuildFixture, CeilingClampCompletesHighArcSolve) {
  // Mortar-arc trajectory with scaling: queries above the 300-ft band clamp
  // to it, so the solve completes finite with the wind's sign.
  constexpr double kMortarZeroMoa = 500.0;
  const std::array<lob::WindPoint, 2> kPts = {{
      {0.0, kCrosswindHeadingDeg, 10.0,
       std::numeric_limits<double>::quiet_NaN()},
      {3000.0, kCrosswindHeadingDeg, 10.0,
       std::numeric_limits<double>::quiet_NaN()},
  }};
  const std::array<uint32_t, 3> kRanges = {900, 1800, 3000};
  std::array<lob::Output, 3> outs{};
  lob::Builder mb = ConfiguredBuilder();
  mb.ZeroAngleMOA(kMortarZeroMoa)
      .WindProfileHeading(kPts)
      .WindShearExponent(kTestShearExponent);
  const lob::Context kCtx = mb.Build();
  ASSERT_EQ(kCtx.error, lob::ErrorT::kNone);
  const size_t kSolved = lob::Solve(kCtx, kRanges, &outs);
  EXPECT_EQ(kSolved, kRanges.size());
  for (size_t i = 0; i < kSolved; ++i) {
    EXPECT_TRUE(std::isfinite(outs.at(i).deflection));
    EXPECT_GT(outs.at(i).deflection, 0.0);
  }
}

TEST_F(WindProfileBuildFixture, TwoPointFlatProfileMatchesUniformSolve) {
  const std::array<lob::WindPoint, 2> kFlat = {{
      {0.0, kCrosswindHeadingDeg, kWindSpeedMph,
       std::numeric_limits<double>::quiet_NaN()},
      {3000.0, kCrosswindHeadingDeg, kWindSpeedMph,
       std::numeric_limits<double>::quiet_NaN()},
  }};
  const std::array<uint32_t, 4> kRanges = {300, 900, 1800, 3000};
  std::array<lob::Output, 4> profile_outs{};
  std::array<lob::Output, 4> uniform_outs{};
  const size_t kNProfile = lob::Solve(builder.WindProfileHeading(kFlat).Build(),
                                      kRanges, &profile_outs);
  lob::Builder ub = ConfiguredBuilder();
  ub.WindHeadingDeg(kCrosswindHeadingDeg).WindSpeedMph(kWindSpeedMph);
  const size_t kNUniform = lob::Solve(ub.Build(), kRanges, &uniform_outs);
  EXPECT_EQ(kNProfile, kNUniform);
  for (size_t i = 0; i < kNProfile; ++i) {
    EXPECT_DOUBLE_EQ(profile_outs.at(i).deflection,
                     uniform_outs.at(i).deflection);
    EXPECT_DOUBLE_EQ(profile_outs.at(i).elevation,
                     uniform_outs.at(i).elevation);
  }
}

TEST_F(WindProfileBuildFixture, CrosswindBlindToInclineAtSolve) {
  const std::array<uint32_t, 3> kRanges = {900, 1800, 2700};
  std::array<lob::Output, 3> flat_outs{};
  std::array<lob::Output, 3> hill_outs{};
  const size_t kNFlat = lob::Solve(builder.WindHeading(lob::ClockAngleT::kIII)
                                       .WindSpeedMph(kWindSpeedMph)
                                       .WindShearExponent(0.0)
                                       .Build(),
                                   kRanges, &flat_outs);
  lob::Builder hb = ConfiguredBuilder();
  hb.WindHeading(lob::ClockAngleT::kIII)
      .WindSpeedMph(kWindSpeedMph)
      .WindShearExponent(0.0)
      .RangeAngleDeg(kInclineDeg);
  const size_t kNHill = lob::Solve(hb.Build(), kRanges, &hill_outs);
  EXPECT_EQ(kNFlat, kNHill);
  for (size_t i = 0; i < kNFlat; ++i) {
    // Residual is pre-existing gravity pitch, not wind (observed ~0.01 @900
    // growing with range; 0.5 catches real wind bugs, which would be inches).
    EXPECT_NEAR(hill_outs.at(i).deflection, flat_outs.at(i).deflection, 0.5);
  }
}

TEST_F(WindProfileBuildFixture, AltitudeScalingGrowsApexDrift) {
  constexpr double kHighArcZeroMoa = 30.0;
  const std::array<lob::WindPoint, 2> kPts = {{
      {0.0, kCrosswindHeadingDeg, 10.0,
       std::numeric_limits<double>::quiet_NaN()},
      {3000.0, kCrosswindHeadingDeg, 10.0,
       std::numeric_limits<double>::quiet_NaN()},
  }};
  const std::array<uint32_t, 3> kRanges = {900, 1800, 3000};
  std::array<lob::Output, 3> plain_outs{};
  std::array<lob::Output, 3> scaled_outs{};
  const lob::Context kPlainCtx = builder.WindProfileHeading(kPts)
                                     .ZeroAngleMOA(kHighArcZeroMoa)
                                     .WindShearExponent(0.0)
                                     .Build();
  ASSERT_EQ(kPlainCtx.error, lob::ErrorT::kNone);
  lob::Builder sb = ConfiguredBuilder();
  sb.ZeroAngleMOA(kHighArcZeroMoa)
      .WindProfileHeading(kPts)
      .WindShearExponent(kTestShearExponent);
  const lob::Context kScaledCtx = sb.Build();
  ASSERT_EQ(kScaledCtx.error, lob::ErrorT::kNone);
  lob::Solve(kPlainCtx, kRanges, &plain_outs);
  lob::Solve(kScaledCtx, kRanges, &scaled_outs);
  for (size_t i = 0; i < kRanges.size(); ++i) {
    EXPECT_GT(scaled_outs.at(i).deflection, plain_outs.at(i).deflection);
  }
}

TEST_F(WindProfileBuildFixture, ZeroWindCountSolvesAsCalm) {
  lob::Builder wb = ConfiguredBuilder();
  wb.WindHeading(lob::ClockAngleT::kIII).WindSpeedMph(kWindSpeedMph);
  lob::Context zeroed = wb.Build();
  ASSERT_EQ(zeroed.error, lob::ErrorT::kNone);
  zeroed.wind_count = 0;  // hand-packed: nodes still hold wind, count says none
  ExpectSameSolution(zeroed, builder.Build());
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity)
TEST_F(WindProfileBuildFixture, RejectsTinyHeightAndExcessiveWindSpeed) {
  constexpr double kShearExp = 0.15;
  constexpr double kMinHeightFt = 1e-3;
  constexpr double kBelowMinHeightFt = 1e-4;
  constexpr double kSubnormalHeightFt = 2.27e-322;
  constexpr double kStdHeightFt = 6.0;
  constexpr double kUnitHeightFt = 1.0;
  constexpr double kNominalWindMph = 10.0;
  constexpr double kRangeMidFt = 1500.0;
  constexpr double kRangeFarFt = 3000.0;
  constexpr double kZeroAngleMoa = 5.0;
  constexpr double kOkSpeedMph = 50000.0;
  constexpr double kTooFastSpeedMph = 70000.0;
  constexpr double kOverflowSpeedMph = 1.5e308;
  constexpr double kShearBaseMph = 1000.0;
  constexpr double kShearExtremeExp = 1000.0;

  auto build_profile = [&](const lob::WindPoint* pts, size_t cnt, double shear,
                           bool fixed_angle) {
    lob::Builder cfg = ConfiguredBuilder();
    if (fixed_angle) {
      cfg.ZeroAngleMOA(kZeroAngleMoa);
    }
    return cfg.WindProfileHeading(pts, cnt)
        .WindShearExponent(shear)
        .Build()
        .error;
  };

  // Height at minimum bound (1e-3 ft) is accepted and stays finite
  const std::array<lob::WindPoint, 2> kMinHeightPts = {{
      {0.0, kCrosswindHeadingDeg, kNominalWindMph, kMinHeightFt},
      {kRangeMidFt, kCrosswindHeadingDeg, kNominalWindMph, kMinHeightFt},
  }};
  EXPECT_EQ(build_profile(kMinHeightPts.data(), kMinHeightPts.size(), kShearExp,
                          false),
            lob::ErrorT::kNone);

  // Height below minimum bound (1e-4 ft and subnormal 2.27e-322 ft) rejected
  const std::array<lob::WindPoint, 2> kTooLowPts = {{
      {0.0, kCrosswindHeadingDeg, kNominalWindMph, kStdHeightFt},
      {kRangeMidFt, kCrosswindHeadingDeg, kNominalWindMph, kBelowMinHeightFt},
  }};
  EXPECT_EQ(
      build_profile(kTooLowPts.data(), kTooLowPts.size(), kShearExp, false),
      lob::ErrorT::kWindProfileInvalid);

  const std::array<lob::WindPoint, 2> kSubnormalHeightPts = {{
      {0.0, kCrosswindHeadingDeg, kNominalWindMph, kStdHeightFt},
      {kRangeFarFt, kCrosswindHeadingDeg, kNominalWindMph, kSubnormalHeightFt},
  }};
  EXPECT_EQ(build_profile(kSubnormalHeightPts.data(),
                          kSubnormalHeightPts.size(), kShearExp, false),
            lob::ErrorT::kWindProfileInvalid);

  // Wind speed within 1e5 fps accepted; > 1e5 fps or overflowing rejected
  const std::array<lob::WindPoint, 1> kOkSpeed = {{
      {0.0, kCrosswindHeadingDeg, kOkSpeedMph, kUnitHeightFt},
  }};
  EXPECT_EQ(build_profile(kOkSpeed.data(), kOkSpeed.size(), 0.0, true),
            lob::ErrorT::kNone);

  const std::array<lob::WindPoint, 1> kTooFastSpeed = {{
      {0.0, kCrosswindHeadingDeg, kTooFastSpeedMph, kUnitHeightFt},
  }};
  EXPECT_EQ(
      build_profile(kTooFastSpeed.data(), kTooFastSpeed.size(), 0.0, true),
      lob::ErrorT::kWindProfileInvalid);

  const std::array<lob::WindPoint, 1> kOverflowSpeed = {{
      {0.0, kCrosswindHeadingDeg, kOverflowSpeedMph, kUnitHeightFt},
  }};
  EXPECT_EQ(
      build_profile(kOverflowSpeed.data(), kOverflowSpeed.size(), 0.0, true),
      lob::ErrorT::kWindProfileInvalid);

  const std::array<lob::WindPoint, 2> kShearOverflowSpeed = {{
      {0.0, kCrosswindHeadingDeg, kNominalWindMph, kUnitHeightFt},
      {kRangeMidFt, kCrosswindHeadingDeg, kShearBaseMph, kMinHeightFt},
  }};
  EXPECT_EQ(build_profile(kShearOverflowSpeed.data(),
                          kShearOverflowSpeed.size(), kUnitHeightFt, false),
            lob::ErrorT::kWindProfileInvalid);
  EXPECT_EQ(build_profile(kShearOverflowSpeed.data(),
                          kShearOverflowSpeed.size(), kShearExtremeExp, false),
            lob::ErrorT::kWindProfileInvalid);
}

TEST_F(WindProfileBuildFixture, RejectsNullProfilePointer) {
  EXPECT_EQ(ConfiguredBuilder().WindProfileHeading(nullptr, 1U).Build().error,
            lob::ErrorT::kWindProfileInvalid);
  EXPECT_EQ(ConfiguredBuilder().WindProfileHeading(nullptr, 0U).Build().error,
            lob::ErrorT::kWindProfileInvalid);
  EXPECT_EQ(ConfiguredBuilder()
                .WindProfileHeading(nullptr, lob::kLobWindPoints + 1U)
                .Build()
                .error,
            lob::ErrorT::kWindProfileTooLong);
}

TEST_F(WindProfileBuildFixture, RejectsNegativeFirstRange) {
  constexpr double kNegativeFirstRangeFt = -10.0;
  constexpr double kSecondRangeFt = 1500.0;
  constexpr double kThirdRangeFt = 1000.0;
  const double kNaN = std::numeric_limits<double>::quiet_NaN();

  const std::array<lob::WindPoint, 2> kNegFirst = {{
      {kNegativeFirstRangeFt, kCrosswindHeadingDeg, kMuzzleWindMph, kNaN},
      {kSecondRangeFt, kCrosswindHeadingDeg, kWindSpeedMph, kNaN},
  }};
  EXPECT_EQ(ConfiguredBuilder().WindProfileHeading(kNegFirst).Build().error,
            lob::ErrorT::kWindProfileNotMonotonic);

  const std::array<lob::WindPoint, 1> kSingleNeg = {{
      {kNegativeFirstRangeFt, kCrosswindHeadingDeg, kMuzzleWindMph, kNaN},
  }};
  EXPECT_EQ(ConfiguredBuilder().WindProfileHeading(kSingleNeg).Build().error,
            lob::ErrorT::kWindProfileNotMonotonic);

  const std::array<lob::WindPoint, 3> kDecreasing = {{
      {0.0, kCrosswindHeadingDeg, kMuzzleWindMph, kNaN},
      {kSecondRangeFt, kCrosswindHeadingDeg, kWindSpeedMph, kNaN},
      {kThirdRangeFt, kCrosswindHeadingDeg, kWindSpeedMph, kNaN},
  }};
  EXPECT_EQ(ConfiguredBuilder().WindProfileHeading(kDecreasing).Build().error,
            lob::ErrorT::kWindProfileNotMonotonic);
}

TEST_F(WindProfileBuildFixture, ZeroAndNegativeProfileWindSpeeds) {
  constexpr double kStationRangeFt = 1500.0;
  constexpr double kNegativeSpeedMph = -10.0;
  constexpr double kOppositeHeadingDeg = 270.0;
  constexpr double kReversedTailHeadingDeg = 180.0;
  constexpr double kTol = 1e-12;
  const double kNaN = std::numeric_limits<double>::quiet_NaN();

  // Zero wind speed across profile stations leaves nodes zero and solves calm
  const std::array<lob::WindPoint, 2> kCalmProfile = {{
      {0.0, kCrosswindHeadingDeg, 0.0, kNaN},
      {kStationRangeFt, kTailwindHeadingDeg, 0.0, kNaN},
  }};
  const lob::Context kCalmCtx =
      ConfiguredBuilder().WindProfileHeading(kCalmProfile).Build();
  ASSERT_EQ(kCalmCtx.error, lob::ErrorT::kNone);
  EXPECT_DOUBLE_EQ(kCalmCtx.wind_nodes.at(0).x_fps, 0.0);
  EXPECT_DOUBLE_EQ(kCalmCtx.wind_nodes.at(0).y_fps, 0.0);
  EXPECT_DOUBLE_EQ(kCalmCtx.wind_nodes.at(0).z_fps, 0.0);
  EXPECT_DOUBLE_EQ(kCalmCtx.wind_nodes.at(1).x_fps, 0.0);
  EXPECT_DOUBLE_EQ(kCalmCtx.wind_nodes.at(1).y_fps, 0.0);
  EXPECT_DOUBLE_EQ(kCalmCtx.wind_nodes.at(1).z_fps, 0.0);
  ExpectSameSolution(kCalmCtx, builder.Build());

  // Negative wind speed reverses direction identically to +speed at +180 deg
  const std::array<lob::WindPoint, 2> kNegCross = {{
      {0.0, kCrosswindHeadingDeg, kNegativeSpeedMph, kNaN},
      {kStationRangeFt, kTailwindHeadingDeg, kNegativeSpeedMph, kNaN},
  }};
  const std::array<lob::WindPoint, 2> kOppositeCross = {{
      {0.0, kOppositeHeadingDeg, kWindSpeedMph, kNaN},
      {kStationRangeFt, kReversedTailHeadingDeg, kWindSpeedMph, kNaN},
  }};
  const lob::Context kNegCtx = ConfiguredBuilder()
                                   .WindProfileHeading(kNegCross)
                                   .RangeAngleDeg(kInclineDeg)
                                   .Build();
  const lob::Context kOppCtx = ConfiguredBuilder()
                                   .WindProfileHeading(kOppositeCross)
                                   .RangeAngleDeg(kInclineDeg)
                                   .Build();
  ASSERT_EQ(kNegCtx.error, lob::ErrorT::kNone);
  ASSERT_EQ(kOppCtx.error, lob::ErrorT::kNone);
  EXPECT_NEAR(kNegCtx.wind_nodes.at(0).z_fps, kOppCtx.wind_nodes.at(0).z_fps,
              kTol);
  EXPECT_NEAR(kNegCtx.wind_nodes.at(1).x_fps, kOppCtx.wind_nodes.at(1).x_fps,
              kTol);
  EXPECT_NEAR(kNegCtx.wind_nodes.at(1).y_fps, kOppCtx.wind_nodes.at(1).y_fps,
              kTol);
  ExpectSameSolution(kNegCtx, kOppCtx);
}

TEST_F(WindProfileBuildFixture, MaxPointsProfileFillsAllNodes) {
  constexpr double kStepFt = 300.0;
  constexpr double kSpeedStepMph = 2.0;
  constexpr size_t kSolveCount = 4;
  constexpr uint32_t kSolveRange0 = 300U;
  constexpr uint32_t kSolveRange1 = 900U;
  constexpr uint32_t kSolveRange2 = 1500U;
  constexpr uint32_t kSolveRange3 = 2100U;
  const double kNaN = std::numeric_limits<double>::quiet_NaN();

  std::array<lob::WindPoint, lob::kLobWindPoints> points{};
  for (size_t i = 0; i < lob::kLobWindPoints; ++i) {
    points.at(i) = {static_cast<double>(i) * kStepFt, kCrosswindHeadingDeg,
                    static_cast<double>(i + 1U) * kSpeedStepMph, kNaN};
  }
  const lob::Context kCtx =
      ConfiguredBuilder().WindProfileHeading(points).Build();
  ASSERT_EQ(kCtx.error, lob::ErrorT::kNone);
  EXPECT_EQ(kCtx.wind_count, lob::kLobWindPoints);
  ExpectMaxPointsNodesMatch(kCtx, kStepFt, kSpeedStepMph);

  const std::array<uint32_t, kSolveCount> kRanges = {
      kSolveRange0, kSolveRange1, kSolveRange2, kSolveRange3};
  std::array<lob::Output, kSolveCount> outs{};
  EXPECT_EQ(lob::Solve(kCtx, kRanges, &outs), kSolveCount);
  EXPECT_GT(outs.back().deflection, 0.0);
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
