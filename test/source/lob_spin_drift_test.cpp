// Copyright (c) 2025  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <vector>

#include "eng_units.hpp"
#include "helpers.hpp"
#include "lob/lob.hpp"
#include "testing.hpp"

namespace tests {

struct LobSpinTestFixture : public testing::Test {
  // Unit under test
  std::unique_ptr<lob::Builder> puut;

  LobSpinTestFixture() : puut(nullptr) {}

  const double kZeroDistance = 300;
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

TEST_F(LobSpinTestFixture, ZeroAngleSearch) {
  ASSERT_NE(puut, nullptr);
  auto input1 = puut->Build();
  auto input2 = puut->ZeroAngleMOA(std::numeric_limits<double>::quiet_NaN())
                    .ZeroDistanceYds(kZeroDistance)
                    .Build();
  const double kError = 0.01;
  EXPECT_NEAR(input1.zero_angle, input2.zero_angle, kError);
}

TEST_F(LobSpinTestFixture, GetSpeedOfSoundFps) {
  ASSERT_NE(puut, nullptr);
  const auto kContext = puut->Build();
  const double kExpectedFps = 1116.45;
  const double kError = 0.001;
  EXPECT_NEAR(kContext.speed_of_sound, kExpectedFps, kError);
}

TEST_F(LobSpinTestFixture, SolveWithoutSpin) {
  ASSERT_NE(puut, nullptr);
  constexpr lob::FpsT kVelocityError(1);
  constexpr lob::FtLbsT kEnergyError(5);
  constexpr lob::MoaT kMoaError(0.1);
  constexpr lob::InchT kInchError(0.5);
  constexpr lob::SecT kTimeOfFlightError(0.01);
  constexpr size_t kSolutionLength = 14;
  const auto kContext = puut->Build();
  EXPECT_TRUE(std::isnan(kContext.spindrift_factor));
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0,    150,  300,  600,  900,  1200, 1500,
      1800, 2100, 2400, 2700, 3000, 4500, 6000};
  const std::vector<lob::Output> kExpected = {
      {0, 5230, 3071, -2.00, 0.00, 0.000},
      {150, 4963, 2992, 0.95, 0.00, 0.049},
      {300, 4706, 2913, 2.92, 0.00, 0.100},
      {600, 4221, 2759, 3.75, 0.00, 0.206},
      {900, 3775, 2609, 0.00, 0.00, 0.318},
      {1200, 3366, 2464, -8.86, 0.00, 0.436},
      {1500, 2992, 2323, -23.45, 0.00, 0.562},
      {1800, 2652, 2187, -44.48, 0.00, 0.695},
      {2100, 2344, 2056, -72.80, 0.00, 0.836},
      {2400, 2064, 1929, -109.37, 0.00, 0.987},
      {2700, 1810, 1806, -155.27, 0.00, 1.148},
      {3000, 1579, 1687, -211.83, 0.00, 1.319},
      {4500, 734, 1150, -721.91, 0.00, 2.397},
      {6000, 499, 949, -1882.11, 0.00, 3.868}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobSpinTestFixture, LitzRightHandSpinDrift) {
  ASSERT_NE(puut, nullptr);
  const double kBarrelTwist = 11.0;
  constexpr lob::FpsT kVelocityError(1);
  constexpr lob::FtLbsT kEnergyError(5);
  constexpr lob::MoaT kMoaError(0.1);
  constexpr lob::InchT kInchError(0.5);
  constexpr lob::SecT kTimeOfFlightError(0.01);
  constexpr size_t kSolutionLength = 14;
  const auto kContext = puut->TwistInchesPerTurn(kBarrelTwist).Build();
  EXPECT_TRUE(std::isnan(kContext.spindrift_factor));
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0,    150,  300,  600,  900,  1200, 1500,
      1800, 2100, 2400, 2700, 3000, 4500, 6000};
  const std::vector<lob::Output> kExpected = {
      {0, 5230, 3071, -2.00, 0.00, 0.000},
      {150, 4963, 2992, 0.95, 0.02, 0.049},
      {300, 4706, 2913, 2.92, 0.06, 0.100},
      {600, 4221, 2759, 3.75, 0.23, 0.206},
      {900, 3775, 2609, 0.00, 0.52, 0.318},
      {1200, 3366, 2464, -8.86, 0.93, 0.436},
      {1500, 2992, 2323, -23.45, 1.47, 0.562},
      {1800, 2652, 2187, -44.48, 2.17, 0.695},
      {2100, 2344, 2056, -72.80, 3.05, 0.836},
      {2400, 2064, 1929, -109.37, 4.12, 0.987},
      {2700, 1810, 1806, -155.27, 5.44, 1.148},
      {3000, 1579, 1687, -211.83, 7.02, 1.319},
      {4500, 734, 1150, -721.91, 20.93, 2.397},
      {6000, 499, 949, -1882.11, 50.22, 3.868}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobSpinTestFixture, LitzRightHandSpinDriftFast) {
  ASSERT_NE(puut, nullptr);
  constexpr double kBarrelTwist = 9.375;
  constexpr lob::FpsT kVelocityError(1);
  constexpr lob::FtLbsT kEnergyError(5);
  constexpr lob::MoaT kMoaError(0.1);
  constexpr lob::InchT kInchError(0.5);
  constexpr lob::SecT kTimeOfFlightError(0.01);
  constexpr size_t kSolutionLength = 14;
  const auto kContext = puut->TwistInchesPerTurn(kBarrelTwist).Build();
  EXPECT_TRUE(std::isnan(kContext.spindrift_factor));
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0,    150,  300,  600,  900,  1200, 1500,
      1800, 2100, 2400, 2700, 3000, 4500, 6000};
  const std::vector<lob::Output> kExpected = {
      {0, 5230, 3071, -2.00, 0.00, 0.000},
      {150, 4963, 2992, 0.95, 0.02, 0.049},
      {300, 4706, 2913, 2.92, 0.08, 0.100},
      {600, 4221, 2759, 3.75, 0.29, 0.206},
      {900, 3775, 2609, 0.00, 0.64, 0.318},
      {1200, 3366, 2464, -8.86, 1.15, 0.436},
      {1500, 2992, 2323, -23.45, 1.83, 0.562},
      {1800, 2652, 2187, -44.48, 2.70, 0.695},
      {2100, 2344, 2056, -72.80, 3.79, 0.836},
      {2400, 2064, 1929, -109.37, 5.13, 0.987},
      {2700, 1810, 1806, -155.27, 6.76, 1.148},
      {3000, 1579, 1687, -211.83, 8.72, 1.319},
      {4500, 734, 1150, -721.91, 26.01, 2.397},
      {6000, 499, 949, -1882.11, 62.42, 3.868}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobSpinTestFixture, LitzLeftHandSpinDrift) {
  ASSERT_NE(puut, nullptr);
  constexpr double kBarrelTwist = -11.0;
  constexpr lob::FpsT kVelocityError(1);
  constexpr lob::FtLbsT kEnergyError(5);
  constexpr lob::MoaT kMoaError(0.1);
  constexpr lob::InchT kInchError(0.5);
  constexpr lob::SecT kTimeOfFlightError(0.01);
  constexpr size_t kSolutionLength = 14;
  const auto kContext = puut->TwistInchesPerTurn(kBarrelTwist).Build();
  EXPECT_TRUE(std::isnan(kContext.spindrift_factor));
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0,    150,  300,  600,  900,  1200, 1500,
      1800, 2100, 2400, 2700, 3000, 4500, 6000};
  const std::vector<lob::Output> kExpected = {
      {0, 5230, 3071, -2.00, 0.00, 0.000},
      {150, 4963, 2992, 0.95, -0.02, 0.049},
      {300, 4706, 2913, 2.92, -0.06, 0.100},
      {600, 4221, 2759, 3.75, -0.23, 0.206},
      {900, 3775, 2609, 0.00, -0.52, 0.318},
      {1200, 3366, 2464, -8.86, -0.93, 0.436},
      {1500, 2992, 2323, -23.45, -1.47, 0.562},
      {1800, 2652, 2187, -44.48, -2.17, 0.695},
      {2100, 2344, 2056, -72.80, -3.05, 0.836},
      {2400, 2064, 1929, -109.37, -4.12, 0.987},
      {2700, 1810, 1806, -155.27, -5.44, 1.148},
      {3000, 1579, 1687, -211.83, -7.02, 1.319},
      {4500, 734, 1150, -721.91, -20.93, 2.397},
      {6000, 499, 949, -1882.11, -50.22, 3.868}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobSpinTestFixture, LitzLeftHandSpinDriftFast) {
  ASSERT_NE(puut, nullptr);
  constexpr double kBarrelTwist = -9.375;
  constexpr lob::FpsT kVelocityError(1);
  constexpr lob::FtLbsT kEnergyError(5);
  constexpr lob::MoaT kMoaError(0.1);
  constexpr lob::InchT kInchError(0.5);
  constexpr lob::SecT kTimeOfFlightError(0.01);
  constexpr size_t kSolutionLength = 14;
  const auto kContext = puut->TwistInchesPerTurn(kBarrelTwist).Build();
  EXPECT_TRUE(std::isnan(kContext.spindrift_factor));
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0,    150,  300,  600,  900,  1200, 1500,
      1800, 2100, 2400, 2700, 3000, 4500, 6000};
  const std::vector<lob::Output> kExpected = {
      {0, 5230, 3071, -2.00, 0.00, 0.000},
      {150, 4963, 2992, 0.95, -0.02, 0.049},
      {300, 4706, 2913, 2.92, -0.08, 0.100},
      {600, 4221, 2759, 3.75, -0.29, 0.206},
      {900, 3775, 2609, 0.00, -0.64, 0.318},
      {1200, 3366, 2464, -8.86, -1.15, 0.436},
      {1500, 2992, 2323, -23.45, -1.83, 0.562},
      {1800, 2652, 2187, -44.48, -2.70, 0.695},
      {2100, 2344, 2056, -72.80, -3.79, 0.836},
      {2400, 2064, 1929, -109.37, -5.13, 0.987},
      {2700, 1810, 1806, -155.27, -6.76, 1.148},
      {3000, 1579, 1687, -211.83, -8.72, 1.319},
      {4500, 734, 1150, -721.91, -26.01, 2.397},
      {6000, 499, 949, -1882.11, -62.42, 3.868}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobSpinTestFixture, BoatrightRightHandSpinDrift) {
  ASSERT_NE(puut, nullptr);
  const double kBarrelTwist = 11.0;
  constexpr lob::FpsT kVelocityError(1);
  constexpr lob::FtLbsT kEnergyError(5);
  constexpr lob::MoaT kMoaError(0.1);
  constexpr lob::InchT kInchError(0.5);
  constexpr lob::SecT kTimeOfFlightError(0.01);
  constexpr size_t kSolutionLength = 14;
  const auto kContext = puut->TwistInchesPerTurn(kBarrelTwist)
                            .NoseLengthInch(kOgiveLength)
                            .TailLengthInch(kTailLength)
                            .BaseDiameterInch(kBaseDiameter)
                            .MeplatDiameterInch(kMeplatDiameter)
                            .OgiveRtR(kRtR)
                            .Build();
  EXPECT_FALSE(std::isnan(kContext.spindrift_factor));
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0,    150,  300,  600,  900,  1200, 1500,
      1800, 2100, 2400, 2700, 3000, 4500, 6000};
  const std::vector<lob::Output> kExpected = {
      {0, 5230, 3071, -2.00, 0.00, 0.000},
      {150, 4963, 2992, 0.95, 0.01, 0.049},
      {300, 4706, 2913, 2.92, 0.04, 0.100},
      {600, 4221, 2759, 3.75, 0.17, 0.206},
      {900, 3775, 2609, 0.00, 0.40, 0.318},
      {1200, 3366, 2464, -8.86, 0.75, 0.436},
      {1500, 2992, 2323, -23.45, 1.22, 0.562},
      {1800, 2652, 2187, -44.48, 1.83, 0.695},
      {2100, 2344, 2056, -72.80, 2.59, 0.836},
      {2400, 2064, 1929, -109.37, 3.54, 0.987},
      {2700, 1810, 1806, -155.27, 4.69, 1.148},
      {3000, 1579, 1687, -211.83, 6.08, 1.319},
      {4500, 734, 1150, -721.91, 17.98, 2.397},
      {6000, 499, 949, -1882.11, 44.10, 3.868}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobSpinTestFixture, BoatrightRightHandSpinDriftFast) {
  ASSERT_NE(puut, nullptr);
  constexpr double kBarrelTwist = 9.375;
  constexpr lob::FpsT kVelocityError(1);
  constexpr lob::FtLbsT kEnergyError(5);
  constexpr lob::MoaT kMoaError(0.1);
  constexpr lob::InchT kInchError(0.5);
  constexpr lob::SecT kTimeOfFlightError(0.01);
  constexpr size_t kSolutionLength = 14;
  const auto kContext = puut->TwistInchesPerTurn(kBarrelTwist)
                            .NoseLengthInch(kOgiveLength)
                            .TailLengthInch(kTailLength)
                            .BaseDiameterInch(kBaseDiameter)
                            .MeplatDiameterInch(kMeplatDiameter)
                            .OgiveRtR(kRtR)
                            .Build();
  EXPECT_FALSE(std::isnan(kContext.spindrift_factor));
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0,    150,  300,  600,  900,  1200, 1500,
      1800, 2100, 2400, 2700, 3000, 4500, 6000};
  const std::vector<lob::Output> kExpected = {
      {0, 5230, 3071, -2.00, 0.00, 0.000},
      {150, 4963, 2992, 0.95, 0.01, 0.049},
      {300, 4706, 2913, 2.92, 0.05, 0.100},
      {600, 4221, 2759, 3.75, 0.21, 0.206},
      {900, 3775, 2609, 0.00, 0.50, 0.318},
      {1200, 3366, 2464, -8.86, 0.92, 0.436},
      {1500, 2992, 2323, -23.45, 1.49, 0.562},
      {1800, 2652, 2187, -44.48, 2.24, 0.695},
      {2100, 2344, 2056, -72.80, 3.18, 0.836},
      {2400, 2064, 1929, -109.37, 4.35, 0.987},
      {2700, 1810, 1806, -155.27, 5.77, 1.148},
      {3000, 1579, 1687, -211.83, 7.47, 1.319},
      {4500, 734, 1150, -721.91, 22.08, 2.397},
      {6000, 499, 949, -1882.11, 54.16, 3.868}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobSpinTestFixture, BoatrightLeftHandSpinDrift) {
  ASSERT_NE(puut, nullptr);
  constexpr double kBarrelTwist = -11.0;
  constexpr lob::FpsT kVelocityError(1);
  constexpr lob::FtLbsT kEnergyError(5);
  constexpr lob::MoaT kMoaError(0.1);
  constexpr lob::InchT kInchError(0.5);
  constexpr lob::SecT kTimeOfFlightError(0.01);
  constexpr size_t kSolutionLength = 14;
  const auto kContext = puut->TwistInchesPerTurn(kBarrelTwist)
                            .NoseLengthInch(kOgiveLength)
                            .TailLengthInch(kTailLength)
                            .BaseDiameterInch(kBaseDiameter)
                            .MeplatDiameterInch(kMeplatDiameter)
                            .OgiveRtR(kRtR)
                            .Build();
  EXPECT_FALSE(std::isnan(kContext.spindrift_factor));
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0,    150,  300,  600,  900,  1200, 1500,
      1800, 2100, 2400, 2700, 3000, 4500, 6000};
  const std::vector<lob::Output> kExpected = {
      {0, 5230, 3071, -2.00, -0.00, 0.000},
      {150, 4963, 2992, 0.95, -0.01, 0.049},
      {300, 4706, 2913, 2.92, -0.04, 0.100},
      {600, 4221, 2759, 3.75, -0.17, 0.206},
      {900, 3775, 2609, 0.00, -0.40, 0.318},
      {1200, 3366, 2464, -8.86, -0.75, 0.436},
      {1500, 2992, 2323, -23.45, -1.22, 0.562},
      {1800, 2652, 2187, -44.48, -1.83, 0.695},
      {2100, 2344, 2056, -72.80, -2.59, 0.836},
      {2400, 2064, 1929, -109.37, -3.54, 0.987},
      {2700, 1810, 1806, -155.27, -4.69, 1.148},
      {3000, 1579, 1687, -211.83, -6.08, 1.319},
      {4500, 734, 1150, -721.91, -17.98, 2.397},
      {6000, 499, 949, -1882.11, -44.10, 3.868}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobSpinTestFixture, BoatrightLeftHandSpinDriftFast) {
  ASSERT_NE(puut, nullptr);
  constexpr double kBarrelTwist = -9.375;
  constexpr lob::FpsT kVelocityError(1);
  constexpr lob::FtLbsT kEnergyError(5);
  constexpr lob::MoaT kMoaError(0.1);
  constexpr lob::InchT kInchError(0.5);
  constexpr lob::SecT kTimeOfFlightError(0.01);
  constexpr size_t kSolutionLength = 14;
  const auto kContext = puut->TwistInchesPerTurn(kBarrelTwist)
                            .NoseLengthInch(kOgiveLength)
                            .TailLengthInch(kTailLength)
                            .BaseDiameterInch(kBaseDiameter)
                            .MeplatDiameterInch(kMeplatDiameter)
                            .OgiveRtR(kRtR)
                            .Build();
  EXPECT_FALSE(std::isnan(kContext.spindrift_factor));
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0,    150,  300,  600,  900,  1200, 1500,
      1800, 2100, 2400, 2700, 3000, 4500, 6000};
  const std::vector<lob::Output> kExpected = {
      {0, 5230, 3071, -2.00, -0.00, 0.000},
      {150, 4963, 2992, 0.95, -0.01, 0.049},
      {300, 4706, 2913, 2.92, -0.05, 0.100},
      {600, 4221, 2759, 3.75, -0.21, 0.206},
      {900, 3775, 2609, 0.00, -0.50, 0.318},
      {1200, 3366, 2464, -8.86, -0.92, 0.436},
      {1500, 2992, 2323, -23.45, -1.49, 0.562},
      {1800, 2652, 2187, -44.48, -2.24, 0.695},
      {2100, 2344, 2056, -72.80, -3.18, 0.836},
      {2400, 2064, 1929, -109.37, -4.35, 0.987},
      {2700, 1810, 1806, -155.27, -5.77, 1.148},
      {3000, 1579, 1687, -211.83, -7.47, 1.319},
      {4500, 734, 1150, -721.91, -22.08, 2.397},
      {6000, 499, 949, -1882.11, -54.16, 3.868}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobSpinTestFixture, LitzSpinDriftFallbackWhenBulletGeometryOmitted) {
  ASSERT_NE(puut, nullptr);
  constexpr double kBarrelTwist = 11.0;
  constexpr uint32_t kDownrangeDistanceFt = 3000U;
  constexpr size_t kRangeCount = 2;
  const auto kContext = puut->TwistInchesPerTurn(kBarrelTwist).Build();
  EXPECT_TRUE(std::isnan(kContext.spindrift_factor));
  EXPECT_TRUE(lob::HasGyroscopicSpin(kContext.stability_factor));

  const std::array<uint32_t, kRangeCount> kRanges = {0, kDownrangeDistanceFt};
  std::array<lob::Output, kRangeCount> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kRangeCount);
  EXPECT_GT(solutions.at(1).deflection, 0.0);
}

TEST_F(LobSpinTestFixture, BoatrightValidationAndPartialGeometryFallbacks) {
  ASSERT_NE(puut, nullptr);
  constexpr double kInvalidOgiveRtRHigh = 1.5;
  constexpr double kBarrelTwist = 11.0;
  const double kInfinity = std::numeric_limits<double>::infinity();
  const double kNaN = std::numeric_limits<double>::quiet_NaN();

  EXPECT_EQ(puut->OgiveRtR(kInvalidOgiveRtRHigh).Build().error,
            lob::ErrorT::kOgiveRtROOR);
  puut->OgiveRtR(kNaN);

  const lob::Context kZeroTwist = puut->TwistInchesPerTurn(0.0).Build();
  ASSERT_EQ(kZeroTwist.error, lob::ErrorT::kNone);
  EXPECT_TRUE(std::isnan(kZeroTwist.stability_factor));
  EXPECT_TRUE(std::isnan(kZeroTwist.spindrift_factor));

  const lob::Context kInfTwist = puut->TwistInchesPerTurn(kInfinity).Build();
  ASSERT_EQ(kInfTwist.error, lob::ErrorT::kNone);
  EXPECT_TRUE(std::isnan(kInfTwist.stability_factor));
  EXPECT_TRUE(std::isnan(kInfTwist.spindrift_factor));

  puut->TwistInchesPerTurn(kBarrelTwist);

  const lob::Context kMissingBase =
      puut->MeplatDiameterInch(kMeplatDiameter).Build();
  ASSERT_EQ(kMissingBase.error, lob::ErrorT::kNone);
  EXPECT_TRUE(std::isnan(kMissingBase.spindrift_factor));

  const lob::Context kMissingNose =
      puut->BaseDiameterInch(kBaseDiameter).Build();
  ASSERT_EQ(kMissingNose.error, lob::ErrorT::kNone);
  EXPECT_TRUE(std::isnan(kMissingNose.spindrift_factor));

  const lob::Context kMissingTail = puut->NoseLengthInch(kOgiveLength).Build();
  ASSERT_EQ(kMissingTail.error, lob::ErrorT::kNone);
  EXPECT_TRUE(std::isnan(kMissingTail.spindrift_factor));

  const lob::Context kMissingRtR = puut->TailLengthInch(kTailLength).Build();
  ASSERT_EQ(kMissingRtR.error, lob::ErrorT::kNone);
  EXPECT_TRUE(std::isnan(kMissingRtR.spindrift_factor));

  const lob::Context kComplete = puut->OgiveRtR(kRtR).Build();
  ASSERT_EQ(kComplete.error, lob::ErrorT::kNone);
  EXPECT_FALSE(std::isnan(kComplete.spindrift_factor));
  EXPECT_GT(kComplete.spindrift_factor, 0.0);
}

TEST_F(LobSpinTestFixture, BoatrightTransonicVelocitySkipsIntegral) {
  ASSERT_NE(puut, nullptr);
  constexpr double kBarrelTwist = 11.0;
  constexpr uint16_t kTransonicVelocityFps = 1200U;
  const lob::Context kContext = puut->TwistInchesPerTurn(kBarrelTwist)
                                    .InitialVelocityFps(kTransonicVelocityFps)
                                    .MeplatDiameterInch(kMeplatDiameter)
                                    .BaseDiameterInch(kBaseDiameter)
                                    .NoseLengthInch(kOgiveLength)
                                    .TailLengthInch(kTailLength)
                                    .OgiveRtR(kRtR)
                                    .Build();
  ASSERT_EQ(kContext.error, lob::ErrorT::kNone);
  EXPECT_DOUBLE_EQ(kContext.spindrift_factor, 0.0);
}

TEST_F(LobSpinTestFixture,
       BoatrightWithCustomTableAndNativeSplineUsesDirectCd) {
  ASSERT_NE(puut, nullptr);
  constexpr double kBarrelTwist = 11.0;
  constexpr double kWindSpeedMph = 10.0;
  constexpr double kWindHeadingDeg = 90.0;
  constexpr float kMaxMach = 5.0F;
  constexpr float kConstCd = 0.25F;
  const std::array<float, 2> kMachs = {0.0F, kMaxMach};
  const std::array<float, 2> kDrags = {kConstCd, kConstCd};

  puut->TwistInchesPerTurn(kBarrelTwist)
      .MeplatDiameterInch(kMeplatDiameter)
      .BaseDiameterInch(kBaseDiameter)
      .NoseLengthInch(kOgiveLength)
      .TailLengthInch(kTailLength)
      .OgiveRtR(kRtR)
      .WindSpeedMph(kWindSpeedMph)
      .WindHeadingDeg(kWindHeadingDeg);

  const lob::Context kCustomCtx = puut->MachVsDragTable(kMachs, kDrags).Build();
  ASSERT_EQ(kCustomCtx.error, lob::ErrorT::kNone);
  EXPECT_FALSE(std::isnan(kCustomCtx.spindrift_factor));
  EXPECT_FALSE(std::isnan(kCustomCtx.aerodynamic_jump));

  const lob::Context kNativeCtx =
      puut->SplineCoefficients(kCustomCtx.drags).Build();
  ASSERT_EQ(kNativeCtx.error, lob::ErrorT::kNone);
  EXPECT_DOUBLE_EQ(kNativeCtx.spindrift_factor, kCustomCtx.spindrift_factor);
  EXPECT_DOUBLE_EQ(kNativeCtx.aerodynamic_jump, kCustomCtx.aerodynamic_jump);
}

TEST_F(LobSpinTestFixture, BoatrightRejectsSubnormalWindHeight) {
  ASSERT_NE(puut, nullptr);
  constexpr double kBarrelTwist = 11.0;
  constexpr double kTailOrHeadHeadingDeg = 0.0;
  constexpr double kTinySpeedMph = 1e-315;
  constexpr double kTinyHeightFt = 1e-310;
  constexpr double kShearExponent = 1.0;
  const std::array<lob::WindPoint, 1> kExtremeProfile = {{
      {0.0, kTailOrHeadHeadingDeg, kTinySpeedMph, kTinyHeightFt},
  }};
  const lob::Context kContext = puut->TwistInchesPerTurn(kBarrelTwist)
                                    .MeplatDiameterInch(kMeplatDiameter)
                                    .BaseDiameterInch(kBaseDiameter)
                                    .NoseLengthInch(kOgiveLength)
                                    .TailLengthInch(kTailLength)
                                    .OgiveRtR(kRtR)
                                    .WindShearExponent(kShearExponent)
                                    .WindProfileHeading(kExtremeProfile)
                                    .Build();
  EXPECT_EQ(kContext.error, lob::ErrorT::kWindProfileInvalid);
}

TEST_F(LobSpinTestFixture, BoatrightSubsonicCrosswindAvoidsNanJump) {
  ASSERT_NE(puut, nullptr);
  constexpr uint16_t kSubsonicVelocityFps = 800U;
  constexpr double kBarrelTwist = 11.0;
  constexpr double kCrosswindMph = 10.0;
  constexpr double kCrosswindDeg = 90.0;
  const lob::Context kLitzRef = puut->TwistInchesPerTurn(kBarrelTwist)
                                    .InitialVelocityFps(kSubsonicVelocityFps)
                                    .WindSpeedMph(kCrosswindMph)
                                    .WindHeadingDeg(kCrosswindDeg)
                                    .Build();
  ASSERT_EQ(kLitzRef.error, lob::ErrorT::kNone);
  ASSERT_TRUE(std::isfinite(kLitzRef.aerodynamic_jump));

  const lob::Context kBoatrightSub = puut->NoseLengthInch(kOgiveLength)
                                         .TailLengthInch(kTailLength)
                                         .BaseDiameterInch(kBaseDiameter)
                                         .MeplatDiameterInch(kMeplatDiameter)
                                         .OgiveRtR(kRtR)
                                         .Build();
  ASSERT_EQ(kBoatrightSub.error, lob::ErrorT::kNone);
  EXPECT_DOUBLE_EQ(kBoatrightSub.spindrift_factor, 0.0);
  EXPECT_DOUBLE_EQ(kBoatrightSub.aerodynamic_jump, kLitzRef.aerodynamic_jump);
}

namespace {
double FindBoreCrossingJump(const lob::Output* pouts, size_t count,
                            double threshold, bool* pcrossed) {
  for (size_t i = 1; i < count; ++i) {
    if (pouts[i - 1].elevation >= threshold && pouts[i].elevation < threshold) {
      *pcrossed = true;
      return std::abs(pouts[i].deflection - pouts[i - 1].deflection);
    }
  }
  *pcrossed = false;
  return 0.0;
}
struct TerminalBoundarySweep {
  bool crossed{false};
  bool ok{true};
  double max_jump{0.0};
  double spindrift_factor{0.0};
};

TerminalBoundarySweep SweepTerminalRangeBoundary(const lob::Builder& base,
                                                 double barrel_twist,
                                                 uint32_t far_range_ft) {
  constexpr double kStartTimeSec = 0.500;
  constexpr double kTimeStepSec = 0.0001;
  constexpr int kSamples = 40;
  TerminalBoundarySweep result{};
  uint32_t prev_range = 0U;
  double prev_drift = 0.0;
  for (int i = 0; i < kSamples; ++i) {
    const double kMaxTime =
        kStartTimeSec + (static_cast<double>(i) * kTimeStepSec);
    lob::Builder no_spin_builder = base;
    lob::Builder spin_builder = base;
    const lob::Context kNoSpinCtx =
        no_spin_builder.MaximumTime(kMaxTime).Build();
    const lob::Context kSpinCtx = spin_builder.TwistInchesPerTurn(barrel_twist)
                                      .MaximumTime(kMaxTime)
                                      .Build();
    result.spindrift_factor = kSpinCtx.spindrift_factor;
    lob::Output no_spin_out{};
    lob::Output spin_out{};
    if (lob::Solve(kNoSpinCtx, far_range_ft, &no_spin_out) != 1U ||
        lob::Solve(kSpinCtx, far_range_ft, &spin_out) != 1U) {
      result.ok = false;
      return result;
    }
    const double kDrift = spin_out.deflection - no_spin_out.deflection;
    const double kStep = std::abs(kDrift - prev_drift);
    if (i > 0 && spin_out.range != prev_range) {
      result.crossed = true;
      result.max_jump = std::max(kStep, result.max_jump);
    }
    prev_range = spin_out.range;
    prev_drift = kDrift;
  }
  return result;
}
}  // namespace

TEST_F(LobSpinTestFixture, BoatrightSpinDriftContinuousAcrossBoreCrossing) {
  ASSERT_NE(puut, nullptr);
  constexpr double kBarrelTwist = 9.375;
  constexpr double kTallOpticHeightIn = 24.0;
  constexpr double kRiseZeroAngleMoa = 5.0;
  constexpr double kMaxContinuousDeltaIn = 2.0;
  const lob::Context kCtx = puut->TwistInchesPerTurn(kBarrelTwist)
                                .OpticHeightInches(kTallOpticHeightIn)
                                .ZeroAngleMOA(kRiseZeroAngleMoa)
                                .NoseLengthInch(kOgiveLength)
                                .TailLengthInch(kTailLength)
                                .BaseDiameterInch(kBaseDiameter)
                                .MeplatDiameterInch(kMeplatDiameter)
                                .OgiveRtR(kRtR)
                                .Build();
  ASSERT_EQ(kCtx.error, lob::ErrorT::kNone);
  ASSERT_GT(kCtx.spindrift_factor, 0.0);

  constexpr uint32_t kStartFt = 100U;
  constexpr uint32_t kStepFt = 5U;
  constexpr size_t kCount = 261U;
  std::array<uint32_t, kCount> ranges{};
  for (size_t i = 0; i < kCount; ++i) {
    ranges.at(i) = kStartFt + (static_cast<uint32_t>(i) * kStepFt);
  }
  std::array<lob::Output, kCount> outs{};
  ASSERT_EQ(lob::Solve(kCtx, ranges, &outs), kCount);

  bool crossed = false;
  const double kJump = FindBoreCrossingJump(outs.data(), outs.size(),
                                            -kTallOpticHeightIn, &crossed);
  ASSERT_TRUE(crossed);
  // With the discontinuity, crossing -24 in adds ~24 * spindrift_factor.
  EXPECT_LT(kJump, kCtx.spindrift_factor * kMaxContinuousDeltaIn);
}

TEST_F(LobSpinTestFixture, BoatrightSpinDriftUsesExactTerminalRange) {
  ASSERT_NE(puut, nullptr);
  constexpr double kBarrelTwist = 9.375;
  constexpr double kHighZeroAngleMoa = 60.0;
  constexpr uint32_t kFarRangeFt = 6000U;
  constexpr double kMaxJumpFactorIn = 0.05;
  const lob::Builder kBase = puut->ZeroAngleMOA(kHighZeroAngleMoa)
                                 .NoseLengthInch(kOgiveLength)
                                 .TailLengthInch(kTailLength)
                                 .BaseDiameterInch(kBaseDiameter)
                                 .MeplatDiameterInch(kMeplatDiameter)
                                 .OgiveRtR(kRtR);

  const TerminalBoundarySweep kSweep =
      SweepTerminalRangeBoundary(kBase, kBarrelTwist, kFarRangeFt);
  ASSERT_TRUE(kSweep.ok);
  ASSERT_GT(kSweep.spindrift_factor, 0.0);
  EXPECT_TRUE(kSweep.crossed);
  // Over 0.1 ms at t=0.5 s, physical drop shifts by ~0.019 in; crossing a
  // half-foot boundary with a rounded range reference jumps by ~0.21 in.
  EXPECT_LT(kSweep.max_jump, kSweep.spindrift_factor * kMaxJumpFactorIn);
}

TEST_F(LobSpinTestFixture, BoatrightUsesLocalGravity) {
  constexpr double kBarrelTwist = 10.0;
  const lob::Builder kBase = puut->ZeroAngleMOA(5.0)
                                 .NoseLengthInch(kOgiveLength)
                                 .TailLengthInch(kTailLength)
                                 .BaseDiameterInch(kBaseDiameter)
                                 .MeplatDiameterInch(kMeplatDiameter)
                                 .OgiveRtR(kRtR)
                                 .TwistInchesPerTurn(kBarrelTwist);
  lob::Builder b_eq = kBase;
  lob::Builder b_pole = kBase;
  const lob::Context kEq = b_eq.LatitudeDeg(0.0).Build();
  const lob::Context kPole = b_pole.LatitudeDeg(90.0).Build();
  ASSERT_EQ(kEq.error, lob::ErrorT::kNone);
  ASSERT_EQ(kPole.error, lob::ErrorT::kNone);
  ASSERT_GT(kEq.spindrift_factor, 0.0);
  ASSERT_GT(kPole.spindrift_factor, 0.0);
  const double kExpectedRatio =
      lob::ContextGravityFpsSq(kPole) / lob::ContextGravityFpsSq(kEq);
  EXPECT_NEAR(kPole.spindrift_factor / kEq.spindrift_factor, kExpectedRatio,
              1e-12);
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