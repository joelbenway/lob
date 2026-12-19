// Copyright (c) 2025  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <memory>
#include <vector>

#include "eng_units.hpp"
#include "lob/lob.hpp"
#include "testing.hpp"

namespace tests {

struct LobCWAJTestFixture : public testing::Test {
  // Unit under test
  std::unique_ptr<lob::Builder> puut;

  LobCWAJTestFixture() : puut(nullptr) {}

  const double kZeroDistance = 300;
  const double kBarrelTwist = 11.0;
  const double kOgiveLength = 0.748;
  const double kTailLength = 0.257;
  const double kMeplatDiameter = 0.069;
  const double kBaseDiameter = 0.276;
  const double kRtR = 0.99;

  void SetUp() override {
    ASSERT_EQ(puut, nullptr);
    puut = std::make_unique<lob::Builder>();
    ASSERT_NE(puut, nullptr);

    // Lapua 250gr FMJBT pg 656, Ballistic Performance of Rifle Bullets - Litz
    const double kTestBC = 0.308;
    const lob::DragFunctionT kDragFunction = lob::DragFunctionT::kG7;
    const double kTestDiameter = 0.338;
    const double kTestWeight = 250.0;
    const double kBulletLength = 1.471;
    const uint16_t kTestMuzzleVelocity = 3071;
    const double kTestZeroAngle = 6.525;
    const double kTestOpticHeight = 2.0;

    puut->BallisticCoefficientPsi(kTestBC)
        .BCDragFunction(kDragFunction)
        .BCAtmosphere(lob::AtmosphereReferenceT::kIcao)
        .DiameterInch(kTestDiameter)
        .MassGrains(kTestWeight)
        .LengthInch(kBulletLength)
        .InitialVelocityFps(kTestMuzzleVelocity)
        .OpticHeightInches(kTestOpticHeight)
        .ZeroAngleMOA(kTestZeroAngle);
  }

  void TearDown() override { puut.reset(); }
};

TEST_F(LobCWAJTestFixture, ZeroAngleSearch) {
  ASSERT_NE(puut, nullptr);
  auto input1 = puut->Build();
  auto input2 = puut->ZeroAngleMOA(std::numeric_limits<double>::quiet_NaN())
                    .ZeroDistanceYds(kZeroDistance)
                    .Build();
  const double kError = 0.01;
  EXPECT_NEAR(input1.zero_angle, input2.zero_angle, kError);
}

TEST_F(LobCWAJTestFixture, GetSpeedOfSoundFps) {
  ASSERT_NE(puut, nullptr);
  const auto kContext = puut->Build();
  const double kExpectedFps = 1116.45;
  const double kError = 0.001;
  EXPECT_NEAR(kContext.speed_of_sound, kExpectedFps, kError);
}

TEST_F(LobCWAJTestFixture, SolveWithoutSpin) {
  ASSERT_NE(puut, nullptr);
  constexpr lob::FpsT kVelocityError(1);
  constexpr lob::FtLbsT kEnergyError(5);
  constexpr lob::MoaT kMoaError(0.1);
  constexpr lob::InchT kInchError(0.5);
  constexpr lob::SecT kTimeOfFlightError(0.01);
  constexpr size_t kSolutionLength = 14;
  const auto kContext = puut->Build();
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0,    150,  300,  600,  900,  1200, 1500,
      1800, 2100, 2400, 2700, 3000, 4500, 6000};
  const std::vector<lob::Output> kExpected = {
      {0, 3071, 5230, -2.00, 0.00, 0.000, 0.0},
      {150, 2992, 4963, 0.95, 0.00, 0.049, 0.0},
      {300, 2913, 4706, 2.92, 0.00, 0.100, 0.0},
      {600, 2759, 4221, 3.75, 0.00, 0.206, 0.0},
      {900, 2609, 3775, 0.00, 0.00, 0.318, 0.0},
      {1200, 2464, 3366, -8.86, 0.00, 0.436, 0.0},
      {1500, 2323, 2992, -23.45, 0.00, 0.562, 0.0},
      {1800, 2187, 2652, -44.48, 0.00, 0.695, 0.0},
      {2100, 2056, 2344, -72.80, 0.00, 0.836, 0.0},
      {2400, 1929, 2064, -109.37, 0.00, 0.987, 0.0},
      {2700, 1806, 1810, -155.27, 0.00, 1.148, 0.0},
      {3000, 1687, 1579, -211.83, 0.00, 1.319, 0.0},
      {4500, 1150, 734, -721.91, 0.00, 2.397, 0.0},
      {6000, 949, 499, -1882.11, 0.00, 3.868, 0.0}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobCWAJTestFixture, LitzRightHandSpinLeftwardWind) {
  ASSERT_NE(puut, nullptr);
  constexpr double kWind = 15.0;
  constexpr lob::ClockAngleT kWindHeading = lob::ClockAngleT::kIX;
  constexpr lob::FpsT kVelocityError(1);
  constexpr lob::FtLbsT kEnergyError(5);
  constexpr lob::MoaT kMoaError(0.1);
  constexpr lob::InchT kInchError(0.5);
  constexpr lob::SecT kTimeOfFlightError(0.01);
  constexpr double kAerodynamicJump = 0.650208;
  constexpr size_t kSolutionLength = 14;
  const auto kContext = puut->TwistInchesPerTurn(kBarrelTwist)
                            .WindSpeedMph(kWind)
                            .WindHeading(kWindHeading)
                            .Build();
  EXPECT_NEAR(kContext.aerodynamic_jump, kAerodynamicJump, kMoaError.Value());
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0,    150,  300,  600,  900,  1200, 1500,
      1800, 2100, 2400, 2700, 3000, 4500, 6000};
  const std::vector<lob::Output> kExpected = {
      {0, 3071, 5230, -2.00, 0.00, 0.000, 0.0},
      {150, 2992, 4963, 1.29, -0.15, 0.049, 0.0},
      {300, 2913, 4706, 3.61, -0.63, 0.100, 0.0},
      {600, 2759, 4221, 5.11, -2.60, 0.206, 0.0},
      {900, 2609, 3775, 2.04, -6.05, 0.318, 0.0},
      {1200, 2464, 3366, -6.13, -11.09, 0.436, 0.0},
      {1500, 2323, 2992, -20.04, -17.86, 0.562, 0.0},
      {1800, 2187, 2652, -40.40, -26.52, 0.695, 0.0},
      {2100, 2056, 2344, -68.04, -37.20, 0.836, 0.0},
      {2400, 1929, 2064, -103.92, -50.11, 0.987, 0.0},
      {2700, 1806, 1810, -149.14, -65.44, 1.148, 0.0},
      {3000, 1687, 1579, -205.02, -83.43, 1.319, 0.0},
      {4500, 1150, 734, -711.75, -225.13, 2.397, 0.0},
      {6000, 949, 499, -1868.59, -455.05, 3.868, 0.0}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobCWAJTestFixture, LitzLeftHandSpinLeftwardWind) {
  ASSERT_NE(puut, nullptr);
  const double kLeftTwist = -1.0 * kBarrelTwist;
  constexpr double kWind = 15.0;
  constexpr lob::ClockAngleT kWindHeading = lob::ClockAngleT::kIX;
  constexpr lob::FpsT kVelocityError(1);
  constexpr lob::FtLbsT kEnergyError(5);
  constexpr lob::MoaT kMoaError(0.1);
  constexpr lob::InchT kInchError(0.5);
  constexpr lob::SecT kTimeOfFlightError(0.01);
  constexpr double kAerodynamicJump = -0.650208;
  constexpr size_t kSolutionLength = 14;
  const auto kContext = puut->TwistInchesPerTurn(kLeftTwist)
                            .WindSpeedMph(kWind)
                            .WindHeading(kWindHeading)
                            .Build();
  EXPECT_NEAR(kContext.aerodynamic_jump, kAerodynamicJump, kMoaError.Value());
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0,    150,  300,  600,  900,  1200, 1500,
      1800, 2100, 2400, 2700, 3000, 4500, 6000};
  const std::vector<lob::Output> kExpected = {
      {0, 3071, 5230, -2.00, 0.00, 0.000, 0.0},
      {150, 2992, 4963, 0.61, -0.19, 0.049, 0.0},
      {300, 2913, 4706, 2.24, -0.75, 0.100, 0.0},
      {600, 2759, 4221, 2.39, -3.07, 0.206, 0.0},
      {900, 2609, 3775, -2.04, -7.09, 0.318, 0.0},
      {1200, 2464, 3366, -11.58, -12.94, 0.436, 0.0},
      {1500, 2323, 2992, -26.85, -20.80, 0.562, 0.0},
      {1800, 2187, 2652, -48.57, -30.85, 0.695, 0.0},
      {2100, 2056, 2344, -77.57, -43.30, 0.836, 0.0},
      {2400, 1929, 2064, -114.82, -58.36, 0.987, 0.0},
      {2700, 1806, 1810, -161.40, -76.31, 1.148, 0.0},
      {3000, 1687, 1579, -218.64, -97.46, 1.319, 0.0},
      {4500, 1150, 734, -732.18, -266.99, 2.397, 0.0},
      {6000, 949, 499, -1895.83, -555.50, 3.868, 0.0}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobCWAJTestFixture, LitzRightHandSpinRightwardWind) {
  ASSERT_NE(puut, nullptr);
  constexpr double kWind = 15.0;
  constexpr lob::ClockAngleT kWindHeading = lob::ClockAngleT::kIII;
  constexpr lob::FpsT kVelocityError(1);
  constexpr lob::FtLbsT kEnergyError(5);
  constexpr lob::MoaT kMoaError(0.1);
  constexpr lob::InchT kInchError(0.5);
  constexpr lob::SecT kTimeOfFlightError(0.01);
  constexpr double kAerodynamicJump = -0.650208;
  constexpr size_t kSolutionLength = 14;
  const auto kContext = puut->TwistInchesPerTurn(kBarrelTwist)
                            .WindSpeedMph(kWind)
                            .WindHeading(kWindHeading)
                            .Build();
  EXPECT_NEAR(kContext.aerodynamic_jump, kAerodynamicJump, kMoaError.Value());
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0,    150,  300,  600,  900,  1200, 1500,
      1800, 2100, 2400, 2700, 3000, 4500, 6000};
  const std::vector<lob::Output> kExpected = {
      {0, 3071, 5230, -2.00, 0.00, 0.000, 0.0},
      {150, 2992, 4963, 0.61, 0.19, 0.049, 0.0},
      {300, 2913, 4706, 2.24, 0.75, 0.100, 0.0},
      {600, 2759, 4221, 2.39, 3.07, 0.206, 0.0},
      {900, 2609, 3775, -2.04, 7.09, 0.318, 0.0},
      {1200, 2464, 3366, -11.58, 12.94, 0.436, 0.0},
      {1500, 2323, 2992, -26.85, 20.80, 0.562, 0.0},
      {1800, 2187, 2652, -48.57, 30.85, 0.695, 0.0},
      {2100, 2056, 2344, -77.57, 43.30, 0.836, 0.0},
      {2400, 1929, 2064, -114.82, 58.36, 0.987, 0.0},
      {2700, 1806, 1810, -161.40, 76.31, 1.148, 0.0},
      {3000, 1687, 1579, -218.64, 97.46, 1.319, 0.0},
      {4500, 1150, 734, -732.18, 266.99, 2.397, 0.0},
      {6000, 949, 499, -1895.83, 555.50, 3.868, 0.0}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobCWAJTestFixture, LitzLeftHandSpinRightwardWind) {
  ASSERT_NE(puut, nullptr);
  const double kLeftTwist = -1.0 * kBarrelTwist;
  constexpr double kWind = 15.0;
  constexpr lob::ClockAngleT kWindHeading = lob::ClockAngleT::kIII;
  constexpr lob::FpsT kVelocityError(1);
  constexpr lob::FtLbsT kEnergyError(5);
  constexpr lob::MoaT kMoaError(0.1);
  constexpr lob::InchT kInchError(0.5);
  constexpr lob::SecT kTimeOfFlightError(0.01);
  constexpr double kAerodynamicJump = 0.650208;
  constexpr size_t kSolutionLength = 14;
  const auto kContext = puut->TwistInchesPerTurn(kLeftTwist)
                            .WindSpeedMph(kWind)
                            .WindHeading(kWindHeading)
                            .Build();
  EXPECT_NEAR(kContext.aerodynamic_jump, kAerodynamicJump, kMoaError.Value());
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0,    150,  300,  600,  900,  1200, 1500,
      1800, 2100, 2400, 2700, 3000, 4500, 6000};
  const std::vector<lob::Output> kExpected = {
      {0, 3071, 5230, -2.00, 0.00, 0.000, 0.0},
      {150, 2992, 4963, 1.29, 0.15, 0.049, 0.0},
      {300, 2913, 4706, 3.61, 0.63, 0.100, 0.0},
      {600, 2759, 4221, 5.11, 2.60, 0.206, 0.0},
      {900, 2609, 3775, 2.04, 6.05, 0.318, 0.0},
      {1200, 2464, 3366, -6.13, 11.09, 0.436, 0.0},
      {1500, 2323, 2992, -20.04, 17.86, 0.562, 0.0},
      {1800, 2187, 2652, -40.40, 26.52, 0.695, 0.0},
      {2100, 2056, 2344, -68.04, 37.20, 0.836, 0.0},
      {2400, 1929, 2064, -103.92, 50.11, 0.987, 0.0},
      {2700, 1806, 1810, -149.14, 65.44, 1.148, 0.0},
      {3000, 1687, 1579, -205.02, 83.43, 1.319, 0.0},
      {4500, 1150, 734, -711.75, 225.13, 2.397, 0.0},
      {6000, 949, 499, -1868.59, 455.05, 3.868, 0.0}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobCWAJTestFixture, BoatrightRightHandSpinLeftwardWind) {
  ASSERT_NE(puut, nullptr);
  constexpr double kWind = 15.0;
  constexpr lob::ClockAngleT kWindHeading = lob::ClockAngleT::kIX;
  constexpr lob::FpsT kVelocityError(1);
  constexpr lob::FtLbsT kEnergyError(5);
  constexpr lob::MoaT kMoaError(0.1);
  constexpr lob::InchT kInchError(0.5);
  constexpr lob::SecT kTimeOfFlightError(0.01);
  constexpr double kAerodynamicJump = 1.052816;
  constexpr size_t kSolutionLength = 14;
  const auto kContext = puut->TwistInchesPerTurn(kBarrelTwist)
                            .WindSpeedMph(kWind)
                            .WindHeading(kWindHeading)
                            .NoseLengthInch(kOgiveLength)
                            .TailLengthInch(kTailLength)
                            .BaseDiameterInch(kBaseDiameter)
                            .MeplatDiameterInch(kMeplatDiameter)
                            .OgiveRtR(kRtR)

                            .Build();
  EXPECT_NEAR(kContext.aerodynamic_jump, kAerodynamicJump, kMoaError.Value());
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0,    150,  300,  600,  900,  1200, 1500,
      1800, 2100, 2400, 2700, 3000, 4500, 6000};
  const std::vector<lob::Output> kExpected = {
      {0, 3071, 5230, -2.00, 0.00, 0.000, 0.0},
      {150, 2992, 4963, 1.50, -0.16, 0.049, 0.0},
      {300, 2913, 4706, 4.03, -0.65, 0.100, 0.0},
      {600, 2759, 4221, 5.95, -2.66, 0.206, 0.0},
      {900, 2609, 3775, 3.31, -6.16, 0.318, 0.0},
      {1200, 2464, 3366, -4.45, -11.26, 0.436, 0.0},
      {1500, 2323, 2992, -17.93, -18.10, 0.562, 0.0},
      {1800, 2187, 2652, -37.87, -26.83, 0.695, 0.0},
      {2100, 2056, 2344, -65.09, -37.62, 0.836, 0.0},
      {2400, 1929, 2064, -100.55, -50.65, 0.987, 0.0},
      {2700, 1806, 1810, -145.35, -66.14, 1.148, 0.0},
      {3000, 1687, 1579, -200.81, -84.32, 1.319, 0.0},
      {4500, 1150, 734, -705.43, -227.99, 2.397, 0.0},
      {6000, 949, 499, -1860.16, -461.35, 3.868, 0.0}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobCWAJTestFixture, BoatrightLeftHandSpinLeftwardWind) {
  ASSERT_NE(puut, nullptr);
  const double kLeftTwist = -1.0 * kBarrelTwist;
  constexpr double kWind = 15.0;
  constexpr lob::ClockAngleT kWindHeading = lob::ClockAngleT::kIX;
  constexpr lob::FpsT kVelocityError(1);
  constexpr lob::FtLbsT kEnergyError(5);
  constexpr lob::MoaT kMoaError(0.1);
  constexpr lob::InchT kInchError(0.5);
  constexpr lob::SecT kTimeOfFlightError(0.01);
  constexpr double kAerodynamicJump = -1.052816;
  constexpr size_t kSolutionLength = 14;
  const auto kContext = puut->TwistInchesPerTurn(kLeftTwist)
                            .WindSpeedMph(kWind)
                            .WindHeading(kWindHeading)
                            .NoseLengthInch(kOgiveLength)
                            .TailLengthInch(kTailLength)
                            .BaseDiameterInch(kBaseDiameter)
                            .MeplatDiameterInch(kMeplatDiameter)
                            .OgiveRtR(kRtR)

                            .Build();
  EXPECT_NEAR(kContext.aerodynamic_jump, kAerodynamicJump, kMoaError.Value());
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0,    150,  300,  600,  900,  1200, 1500,
      1800, 2100, 2400, 2700, 3000, 4500, 6000};
  const std::vector<lob::Output> kExpected = {
      {0, 3071, 5230, -2.00, 0.00, 0.000, 0.0},
      {150, 2992, 4963, 0.40, -0.18, 0.049, 0.0},
      {300, 2913, 4706, 1.82, -0.73, 0.100, 0.0},
      {600, 2759, 4221, 1.54, -3.01, 0.206, 0.0},
      {900, 2609, 3775, -3.31, -6.97, 0.318, 0.0},
      {1200, 2464, 3366, -13.27, -12.75, 0.436, 0.0},
      {1500, 2323, 2992, -28.96, -20.53, 0.562, 0.0},
      {1800, 2187, 2652, -51.10, -30.48, 0.695, 0.0},
      {2100, 2056, 2344, -80.52, -42.81, 0.836, 0.0},
      {2400, 1929, 2064, -118.19, -57.74, 0.987, 0.0},
      {2700, 1806, 1810, -165.20, -75.52, 1.148, 0.0},
      {3000, 1687, 1579, -222.86, -96.48, 1.319, 0.0},
      {4500, 1150, 734, -738.50, -263.95, 2.397, 0.0},
      {6000, 949, 499, -1904.26, -549.57, 3.868, 0.0}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobCWAJTestFixture, BoatrightRightHandSpinRightwardWind) {
  ASSERT_NE(puut, nullptr);
  constexpr double kWind = 15.0;
  constexpr lob::ClockAngleT kWindHeading = lob::ClockAngleT::kIII;
  constexpr lob::FpsT kVelocityError(1);
  constexpr lob::FtLbsT kEnergyError(5);
  constexpr lob::MoaT kMoaError(0.1);
  constexpr lob::InchT kInchError(0.5);
  constexpr lob::SecT kTimeOfFlightError(0.01);
  constexpr double kAerodynamicJump = -1.052816;
  constexpr size_t kSolutionLength = 14;
  const auto kContext = puut->TwistInchesPerTurn(kBarrelTwist)
                            .WindSpeedMph(kWind)
                            .WindHeading(kWindHeading)
                            .NoseLengthInch(kOgiveLength)
                            .TailLengthInch(kTailLength)
                            .BaseDiameterInch(kBaseDiameter)
                            .MeplatDiameterInch(kMeplatDiameter)
                            .OgiveRtR(kRtR)

                            .Build();
  EXPECT_NEAR(kContext.aerodynamic_jump, kAerodynamicJump, kMoaError.Value());
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0,    150,  300,  600,  900,  1200, 1500,
      1800, 2100, 2400, 2700, 3000, 4500, 6000};
  const std::vector<lob::Output> kExpected = {
      {0, 3071, 5230, -2.00, 0.00, 0.000, 0.0},
      {150, 2992, 4963, 0.40, 0.18, 0.049, 0.0},
      {300, 2913, 4706, 1.82, 0.73, 0.100, 0.0},
      {600, 2759, 4221, 1.54, 3.01, 0.206, 0.0},
      {900, 2609, 3775, -3.31, 6.97, 0.318, 0.0},
      {1200, 2464, 3366, -13.27, 12.75, 0.436, 0.0},
      {1500, 2323, 2992, -28.96, 20.53, 0.562, 0.0},
      {1800, 2187, 2652, -51.10, 30.48, 0.695, 0.0},
      {2100, 2056, 2344, -80.52, 42.81, 0.836, 0.0},
      {2400, 1929, 2064, -118.19, 57.74, 0.987, 0.0},
      {2700, 1806, 1810, -165.20, 75.52, 1.148, 0.0},
      {3000, 1687, 1579, -222.86, 96.48, 1.319, 0.0},
      {4500, 1150, 734, -738.50, 263.95, 2.397, 0.0},
      {6000, 949, 499, -1904.26, 549.57, 3.868, 0.0}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobCWAJTestFixture, BoatrightLeftHandSpinRightwardWind) {
  ASSERT_NE(puut, nullptr);
  const double kLeftTwist = -1.0 * kBarrelTwist;
  constexpr double kWind = 15.0;
  constexpr lob::ClockAngleT kWindHeading = lob::ClockAngleT::kIII;
  constexpr lob::FpsT kVelocityError(1);
  constexpr lob::FtLbsT kEnergyError(5);
  constexpr lob::MoaT kMoaError(0.1);
  constexpr lob::InchT kInchError(0.5);
  constexpr lob::SecT kTimeOfFlightError(0.01);
  constexpr double kAerodynamicJump = 1.052816;
  constexpr size_t kSolutionLength = 14;
  const auto kContext = puut->TwistInchesPerTurn(kLeftTwist)
                            .WindSpeedMph(kWind)
                            .WindHeading(kWindHeading)
                            .NoseLengthInch(kOgiveLength)
                            .TailLengthInch(kTailLength)
                            .BaseDiameterInch(kBaseDiameter)
                            .MeplatDiameterInch(kMeplatDiameter)
                            .OgiveRtR(kRtR)

                            .Build();
  EXPECT_NEAR(kContext.aerodynamic_jump, kAerodynamicJump, kMoaError.Value());
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0,    150,  300,  600,  900,  1200, 1500,
      1800, 2100, 2400, 2700, 3000, 4500, 6000};
  const std::vector<lob::Output> kExpected = {
      {0, 3071, 5230, -2.00, 0.00, 0.000, 0.0},
      {150, 2992, 4963, 1.50, 0.16, 0.049, 0.0},
      {300, 2913, 4706, 4.03, 0.65, 0.100, 0.0},
      {600, 2759, 4221, 5.95, 2.66, 0.206, 0.0},
      {900, 2609, 3775, 3.31, 6.16, 0.318, 0.0},
      {1200, 2464, 3366, -4.45, 11.26, 0.436, 0.0},
      {1500, 2323, 2992, -17.93, 18.10, 0.562, 0.0},
      {1800, 2187, 2652, -37.87, 26.83, 0.695, 0.0},
      {2100, 2056, 2344, -65.09, 37.62, 0.836, 0.0},
      {2400, 1929, 2064, -100.55, 50.65, 0.987, 0.0},
      {2700, 1806, 1810, -145.35, 66.14, 1.148, 0.0},
      {3000, 1687, 1579, -200.81, 84.32, 1.319, 0.0},
      {4500, 1150, 734, -705.43, 227.99, 2.397, 0.0},
      {6000, 949, 499, -1860.16, 461.35, 3.868, 0.0}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

struct Shot {
  double diameter;
  double length;
  double mass;
  double nose_length;
  double tail_length;
  double base_diameter;
  double meplat_diameter;
  double ogive_rtr;
  double g1_bc;
  uint16_t velocity;
  double twist;
  double litz;
  double boatright;
};

struct CWAJParameterizedFixture : public ::testing::TestWithParam<Shot> {
  lob::Builder builder;
  void SetUp() override {
    const double kZero = 5.0;
    const double kZWind = 10.0;
    builder.BCAtmosphere(lob::AtmosphereReferenceT::kIcao)
        .BCDragFunction(lob::DragFunctionT::kG1)
        .ZeroAngleMOA(kZero)
        .WindHeading(lob::ClockAngleT::kIII)
        .WindSpeedMph(kZWind);
  }
};

TEST_P(CWAJParameterizedFixture, Boatright) {
  const Shot kShot = GetParam();
  const auto kA = builder.DiameterInch(kShot.diameter)
                      .LengthInch(kShot.length)
                      .MassGrains(kShot.mass)
                      .NoseLengthInch(kShot.nose_length)
                      .TailLengthInch(kShot.tail_length)
                      .MeplatDiameterInch(kShot.meplat_diameter)
                      .BaseDiameterInch(kShot.base_diameter)
                      .OgiveRtR(kShot.ogive_rtr)
                      .BallisticCoefficientPsi(kShot.g1_bc)
                      .InitialVelocityFps(kShot.velocity)
                      .TwistInchesPerTurn(kShot.twist)
                      .Build();

  const double kError = std::abs(kShot.boatright) * 0.10;
  EXPECT_NEAR(kA.aerodynamic_jump, kShot.boatright, kError);
}

TEST_P(CWAJParameterizedFixture, Litz) {
  const Shot kShot = GetParam();
  const auto kA = builder.DiameterInch(kShot.diameter)
                      .LengthInch(kShot.length)
                      .MassGrains(kShot.mass)
                      .BallisticCoefficientPsi(kShot.g1_bc)
                      .InitialVelocityFps(kShot.velocity)
                      .TwistInchesPerTurn(kShot.twist)
                      .Build();
  EXPECT_NEAR(kA.aerodynamic_jump, kShot.litz, .01);
}

namespace {
// This test data was originally supposed to come from the solution data
// presented in Calculating Aerodynamic Jump for Firing Point Conditions –
// Boatright & Ruiz – rev. June/2018
// However, I believe the table of solutions published to be the result of
// errant calculations so they may not match the data here. Oddly enough the
// Litz calculations are fine.

const Shot kBarnesLRXBT{0.308, 1.621, 200.0, 0.780, 0.210,  0.268, 0.0,
                        0.80,  0.549, 2900U, 10.0,  -0.324, -0.642};
const Shot kCuttingEdgeHPBT{0.308, 1.458, 180.0, 0.602, 0.240,  0.249, 0.060,
                            0.70,  0.478, 3000U, 10.0,  -0.368, -0.568};
const Shot kLehighMatchSolid{0.408, 2.085, 400.0, 1.155, 0.320,  0.326, 0.0,
                             0.78,  0.759, 2700U, 11.0,  -0.370, -0.426};
/*const Shot kSMK168{0.308, 1.215, 168.0, 0.690, 0.1401, 0.242, 0.065,
                   0.900, 0.426, 2800U,  12.0,   -0.400,  -0.424};*/
const Shot kGSCustomSP{0.338, 1.771, 232.0, 1.036, 0.346,  0.238, 0.020,
                       0.60,  0.604, 3100U, 9.0,   -0.370, -0.363};
const Shot kSMK220{0.308, 1.489, 220.0, 0.672, 0.230,  0.234, 0.070,
                   0.95,  0.607, 2700U, 10.0,  -0.384, -0.415};
const Shot kNoslerBT{0.277, 1.293, 140.0, 0.688, 0.080,  0.243, 0.00,
                     1.00,  0.440, 3100U, 9.0,   -0.390, -0.744};
const Shot kSMK80{0.224, 1.066, 80.0,  0.629, 0.135,  0.183, 0.060,
                  0.98,  0.425, 3100U, 7.0,   -0.407, -0.760};
const Shot kBergerBTFB{0.308, 1.250, 155.5, 0.825, 0.160,  0.264, 0.062,
                       0.96,  0.464, 2800U, 10.0,  -0.437, -0.824};
const Shot kBergerVLD{0.224, 0.976, 70.0,  0.471, 0.150,  0.177, 0.052,
                      0.53,  0.371, 3000U, 7.0,   -0.440, -0.711};
const Shot kHornadyBTHP{0.338, 1.724, 285.0, 0.871, 0.260,  0.265, 0.075,
                        0.82,  0.696, 2800U, 9.0,   -0.425, -0.680};
}  // namespace

INSTANTIATE_TEST_SUITE_P(
    CWAJTests, CWAJParameterizedFixture,
    ::testing::Values(
        kBarnesLRXBT,       // Barnes .308 caliber 200 gr LRXBT
        kCuttingEdgeHPBT,   // Cutting Edge .308 caliber 180 gr HPBT
        kLehighMatchSolid,  // Lehigh .408 caliber 400 gr Match Solid
        kGSCustomSP,        // GS Custom .338 caliber 232 gr SP
        kSMK220,            // Sierra .308 caliber 220 gr MatchKing
        kNoslerBT,          // Nosler .270 caliber 140 gr Ballistic Tip
        kSMK80,             // Sierra .224 caliber 80 gr MatchKing
        kBergerBTFB,        // Berger .308 caliber 155.5 gr BT FULLBORE
        kBergerVLD,         // Berger .224 caliber 70 gr VLD
        kHornadyBTHP));     // Hornady .338 caliber 285 gr BTHP Match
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