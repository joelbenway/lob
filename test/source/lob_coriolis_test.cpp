// Copyright (c) 2025  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

#include <gtest/gtest.h>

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

struct LobCoriolisTestFixture : public testing::Test {
  // Unit under test
  std::unique_ptr<lob::Builder> puut;

  LobCoriolisTestFixture() : puut(nullptr) {}

  void SetUp() override {
    ASSERT_EQ(puut, nullptr);
    puut = std::make_unique<lob::Builder>();
    ASSERT_NE(puut, nullptr);

    const double kTestBC = 0.33;
    const lob::DragFunctionT kDragFunction = lob::DragFunctionT::kG7;
    const double kTestDiameter = 0.510;
    const double kTestWeight = 661.0;
    const uint16_t kTestMuzzleVelocity = 2800;
    const double kTestZeroAngle = 5.06;
    const double kTestOpticHeight = 3.0;

    puut->BallisticCoefficientPsi(kTestBC)
        .BCDragFunction(kDragFunction)
        .BCAtmosphere(lob::AtmosphereReferenceT::kIcao)
        .DiameterInch(kTestDiameter)
        .MassGrains(kTestWeight)
        .InitialVelocityFps(kTestMuzzleVelocity)
        .ZeroAngleMOA(kTestZeroAngle)
        .OpticHeightInches(kTestOpticHeight);
  }

  void TearDown() override { puut.reset(); }
};

TEST_F(LobCoriolisTestFixture, ZeroAngleSearch) {
  ASSERT_NE(puut, nullptr);
  auto input1 = puut->Build();
  const double kZeroRange = 100.0;
  auto input2 =
      puut->ZeroAngleMOA(lob::NaN()).ZeroDistanceYds(kZeroRange).Build();
  const double kError = 0.01;
  EXPECT_NEAR(input1.zero_angle, input2.zero_angle, kError);
}

TEST_F(LobCoriolisTestFixture, GetSpeedOfSoundFps) {
  ASSERT_NE(puut, nullptr);
  const auto kContext = puut->Build();
  const double kExpectedFps = 1116.45;
  const double kError = 0.001;
  EXPECT_NEAR(kContext.speed_of_sound, kExpectedFps, kError);
}

TEST_F(LobCoriolisTestFixture, SolveWithoutCoriolisEffect) {
  ASSERT_NE(puut, nullptr);
  constexpr lob::FpsT kVelocityError(2);
  constexpr lob::FtLbsT kEnergyError(lob::NaN());
  constexpr lob::MoaT kMoaError(0.5);
  constexpr lob::InchT kInchError(lob::NaN());
  constexpr lob::SecT kTimeOfFlightError(0.01);
  constexpr size_t kSolutionLength = 16;
  const auto kContext = puut->Build();
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0,    150,  300,  600,  900,  1200, 1500, 1800,
      2100, 2400, 2700, 3000, 4500, 6000, 7500, 9000};
  const std::vector<lob::Output> kExpected = {
      {0, 11496, 2800, -3.00, 0.00, 0.000},
      {150, 10919, 2729, -0.91, 0.00, 0.054},
      {300, 10366, 2659, 0.01, 0.00, 0.110},
      {600, 9323, 2522, -1.91, 0.00, 0.226},
      {900, 8363, 2388, -9.30, 0.00, 0.348},
      {1200, 7483, 2259, -22.80, 0.00, 0.477},
      {1500, 6679, 2134, -43.10, 0.00, 0.614},
      {1800, 5944, 2013, -71.04, 0.00, 0.758},
      {2100, 5273, 1896, -107.58, 0.00, 0.912},
      {2400, 4660, 1783, -153.77, 0.00, 1.075},
      {2700, 4099, 1672, -210.94, 0.00, 1.249},
      {3000, 3589, 1564, -280.55, 0.00, 1.434},
      {4500, 1741, 1090, -891.15, 0.00, 2.589},
      {6000, 1295, 940, -2208.54, 0.00, 4.090},
      {7500, 1039, 842, -4520.81, 0.00, 5.793},
      {9000, 848, 761, -8096.45, 0.00, 7.707}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobCoriolisTestFixture, NorthernHemisphereDeflectionNorth) {
  ASSERT_NE(puut, nullptr);
  constexpr double kLatitude = 45.0;
  constexpr double kAzimuth = 0.0;  // North
  constexpr double kInchError = 0.1;
  constexpr size_t kSolutionLength = 16;
  const auto kContext1 = puut->LatitudeDeg(kLatitude).Build();
  const auto kContext2 =
      puut->LatitudeDeg(kLatitude).AzimuthDeg(kAzimuth).Build();
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0,    150,  300,  600,  900,  1200, 1500, 1800,
      2100, 2400, 2700, 3000, 4500, 6000, 7500, 9000};
  const std::array<double, kSolutionLength> kExpectedElevationDifference = {
      0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0,
      0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
  const std::array<double, kSolutionLength> kExpectedDeflectionDifference = {
      0.0,  0.01, 0.02, 0.08, 0.19, 0.34,  0.54,  0.8,
      1.11, 1.48, 1.92, 2.42, 6.14, 12.49, 22.12, 35.65};

  std::array<lob::Output, kSolutionLength> solutions1 = {};
  std::array<lob::Output, kSolutionLength> solutions2 = {};
  lob::Solve(kContext1, kRanges, &solutions1);
  lob::Solve(kContext2, kRanges, &solutions2);
  VerifySolutionDifferences(solutions1, solutions2,
                            kExpectedElevationDifference,
                            kExpectedDeflectionDifference, kInchError);
}

TEST_F(LobCoriolisTestFixture, NorthernHemisphereDeflectionEast) {
  ASSERT_NE(puut, nullptr);
  constexpr double kLatitude = 45.0;
  constexpr double kAzimuth = 90.0;  // East
  constexpr double kInchError = 0.1;
  constexpr size_t kSolutionLength = 16;
  const auto kContext1 = puut->LatitudeDeg(kLatitude).Build();
  const auto kContext2 =
      puut->LatitudeDeg(kLatitude).AzimuthDeg(kAzimuth).Build();
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0,    150,  300,  600,  900,  1200, 1500, 1800,
      2100, 2400, 2700, 3000, 4500, 6000, 7500, 9000};
  const std::array<double, kSolutionLength> kExpectedElevationDifference = {
      0.0,  0.0,  0.02, 0.08, 0.19, 0.35,  0.55,  0.8,
      1.11, 1.48, 1.91, 2.41, 6.08, 12.25, 21.54, 34.40};
  const std::array<double, kSolutionLength> kExpectedDeflectionDifference = {
      0.0,  0.01, 0.02, 0.08, 0.19, 0.34,  0.54,  0.8,
      1.11, 1.48, 1.91, 2.41, 6.07, 12.24, 21.38, 33.88};

  std::array<lob::Output, kSolutionLength> solutions1 = {};
  std::array<lob::Output, kSolutionLength> solutions2 = {};
  lob::Solve(kContext1, kRanges, &solutions1);
  lob::Solve(kContext2, kRanges, &solutions2);
  VerifySolutionDifferences(solutions1, solutions2,
                            kExpectedElevationDifference,
                            kExpectedDeflectionDifference, kInchError);
}

TEST_F(LobCoriolisTestFixture,
       NorthernHemisphereDeflectionEastNegativeAzimuth) {
  ASSERT_NE(puut, nullptr);
  constexpr double kLatitude = 45.0;
  constexpr double kAzimuth = -270.0;  // East
  constexpr double kInchError = 0.1;
  constexpr size_t kSolutionLength = 16;
  const auto kContext1 = puut->LatitudeDeg(kLatitude).Build();
  const auto kContext2 =
      puut->LatitudeDeg(kLatitude).AzimuthDeg(kAzimuth).Build();
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0,    150,  300,  600,  900,  1200, 1500, 1800,
      2100, 2400, 2700, 3000, 4500, 6000, 7500, 9000};
  const std::array<double, kSolutionLength> kExpectedElevationDifference = {
      0.0,  0.0,  0.02, 0.08, 0.19, 0.35,  0.55,  0.8,
      1.11, 1.48, 1.91, 2.41, 6.08, 12.25, 21.54, 34.40};
  const std::array<double, kSolutionLength> kExpectedDeflectionDifference = {
      0.0,  0.01, 0.02, 0.08, 0.19, 0.34,  0.54,  0.8,
      1.11, 1.48, 1.91, 2.41, 6.07, 12.24, 21.38, 33.88};

  std::array<lob::Output, kSolutionLength> solutions1 = {};
  std::array<lob::Output, kSolutionLength> solutions2 = {};
  lob::Solve(kContext1, kRanges, &solutions1);
  lob::Solve(kContext2, kRanges, &solutions2);
  VerifySolutionDifferences(solutions1, solutions2,
                            kExpectedElevationDifference,
                            kExpectedDeflectionDifference, kInchError);
}

TEST_F(LobCoriolisTestFixture, NorthernHemisphereDeflectionSouth) {
  ASSERT_NE(puut, nullptr);
  constexpr double kLatitude = 45.0;
  constexpr double kAzimuth = 180.0;  // South
  constexpr double kInchError = 0.1;
  constexpr size_t kSolutionLength = 16;
  const auto kContext1 = puut->LatitudeDeg(kLatitude).Build();
  const auto kContext2 =
      puut->LatitudeDeg(kLatitude).AzimuthDeg(kAzimuth).Build();
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0,    150,  300,  600,  900,  1200, 1500, 1800,
      2100, 2400, 2700, 3000, 4500, 6000, 7500, 9000};
  const std::array<double, kSolutionLength> kExpectedElevationDifference = {
      0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0,
      0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
  const std::array<double, kSolutionLength> kExpectedDeflectionDifference = {
      0.0,  0.01, 0.02, 0.08, 0.19, 0.34,  0.54,  0.8,
      1.11, 1.47, 1.9,  2.39, 6.01, 11.99, 20.64, 32.1};

  std::array<lob::Output, kSolutionLength> solutions1 = {};
  std::array<lob::Output, kSolutionLength> solutions2 = {};
  lob::Solve(kContext1, kRanges, &solutions1);
  lob::Solve(kContext2, kRanges, &solutions2);
  VerifySolutionDifferences(solutions1, solutions2,
                            kExpectedElevationDifference,
                            kExpectedDeflectionDifference, kInchError);
}

TEST_F(LobCoriolisTestFixture,
       NorthernHemisphereDeflectionSouthNegativeAzimuth) {
  ASSERT_NE(puut, nullptr);
  constexpr double kLatitude = 45.0;
  constexpr double kAzimuth = -180.0;  // South
  constexpr double kInchError = 0.1;
  constexpr size_t kSolutionLength = 16;
  const auto kContext1 = puut->LatitudeDeg(kLatitude).Build();
  const auto kContext2 =
      puut->LatitudeDeg(kLatitude).AzimuthDeg(kAzimuth).Build();
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0,    150,  300,  600,  900,  1200, 1500, 1800,
      2100, 2400, 2700, 3000, 4500, 6000, 7500, 9000};
  const std::array<double, kSolutionLength> kExpectedElevationDifference = {
      0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0,
      0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
  const std::array<double, kSolutionLength> kExpectedDeflectionDifference = {
      0.0,  0.01, 0.02, 0.08, 0.19, 0.34,  0.54,  0.8,
      1.11, 1.47, 1.9,  2.39, 6.01, 11.99, 20.64, 32.1};

  std::array<lob::Output, kSolutionLength> solutions1 = {};
  std::array<lob::Output, kSolutionLength> solutions2 = {};
  lob::Solve(kContext1, kRanges, &solutions1);
  lob::Solve(kContext2, kRanges, &solutions2);
  VerifySolutionDifferences(solutions1, solutions2,
                            kExpectedElevationDifference,
                            kExpectedDeflectionDifference, kInchError);
}

TEST_F(LobCoriolisTestFixture, NorthernHemisphereCoriolisDeflectionWest) {
  ASSERT_NE(puut, nullptr);
  constexpr double kLatitude = 45.0;
  constexpr double kAzimuth = 270.0;  // West
  constexpr double kInchError = 0.1;
  constexpr size_t kSolutionLength = 16;
  const auto kContext1 = puut->LatitudeDeg(kLatitude).Build();
  const auto kContext2 =
      puut->LatitudeDeg(kLatitude).AzimuthDeg(kAzimuth).Build();
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0,    150,  300,  600,  900,  1200, 1500, 1800,
      2100, 2400, 2700, 3000, 4500, 6000, 7500, 9000};
  const std::array<double, kSolutionLength> kExpectedElevationDifference = {
      -0.0,  -0.01, -0.03, -0.09, -0.19, -0.34, -0.54,  -0.8,
      -1.11, -1.48, -1.90, -2.4,  -6.07, -12.3, -21.45, -34.4};
  const std::array<double, kSolutionLength> kExpectedDeflectionDifference = {
      0.0,  0.01, 0.02, 0.08, 0.19, 0.34,  0.54,  0.8,
      1.11, 1.48, 1.91, 2.41, 6.07, 12.24, 21.38, 33.88};

  std::array<lob::Output, kSolutionLength> solutions1 = {};
  std::array<lob::Output, kSolutionLength> solutions2 = {};
  lob::Solve(kContext1, kRanges, &solutions1);
  lob::Solve(kContext2, kRanges, &solutions2);
  VerifySolutionDifferences(solutions1, solutions2,
                            kExpectedElevationDifference,
                            kExpectedDeflectionDifference, kInchError);
}

TEST_F(LobCoriolisTestFixture,
       NorthernHemisphereCoriolisDeflectionWestNegativeAzimuth) {
  ASSERT_NE(puut, nullptr);
  constexpr double kLatitude = 45.0;
  constexpr double kAzimuth = -90.0;  // West
  constexpr double kInchError = 0.1;
  constexpr size_t kSolutionLength = 16;
  const auto kContext1 = puut->LatitudeDeg(kLatitude).Build();
  const auto kContext2 =
      puut->LatitudeDeg(kLatitude).AzimuthDeg(kAzimuth).Build();
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0,    150,  300,  600,  900,  1200, 1500, 1800,
      2100, 2400, 2700, 3000, 4500, 6000, 7500, 9000};
  const std::array<double, kSolutionLength> kExpectedElevationDifference = {
      -0.0,  -0.01, -0.03, -0.09, -0.19, -0.34, -0.54,  -0.8,
      -1.11, -1.48, -1.90, -2.4,  -6.07, -12.3, -21.45, -34.4};
  const std::array<double, kSolutionLength> kExpectedDeflectionDifference = {
      0.0,  0.01, 0.02, 0.08, 0.19, 0.34,  0.54,  0.8,
      1.11, 1.48, 1.91, 2.41, 6.07, 12.24, 21.38, 33.88};

  std::array<lob::Output, kSolutionLength> solutions1 = {};
  std::array<lob::Output, kSolutionLength> solutions2 = {};
  lob::Solve(kContext1, kRanges, &solutions1);
  lob::Solve(kContext2, kRanges, &solutions2);
  VerifySolutionDifferences(solutions1, solutions2,
                            kExpectedElevationDifference,
                            kExpectedDeflectionDifference, kInchError);
}

TEST_F(LobCoriolisTestFixture, SouthernHemisphereCoriolisDeflectionNorth) {
  ASSERT_NE(puut, nullptr);
  constexpr double kLatitude = -45.0;
  constexpr double kAzimuth = 0.0;  // North
  constexpr double kInchError = 0.1;
  constexpr size_t kSolutionLength = 16;
  const auto kContext1 = puut->LatitudeDeg(kLatitude).Build();
  const auto kContext2 =
      puut->LatitudeDeg(kLatitude).AzimuthDeg(kAzimuth).Build();
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0,    150,  300,  600,  900,  1200, 1500, 1800,
      2100, 2400, 2700, 3000, 4500, 6000, 7500, 9000};
  const std::array<double, kSolutionLength> kExpectedElevationDifference = {
      0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0,
      0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
  const std::array<double, kSolutionLength> kExpectedDeflectionDifference = {
      0.0,   -0.01, -0.02, -0.08, -0.19, -0.34,  -0.54,  -0.8,
      -1.11, -1.47, -1.9,  -2.39, -6.01, -11.99, -20.64, -32.1};

  std::array<lob::Output, kSolutionLength> solutions1 = {};
  std::array<lob::Output, kSolutionLength> solutions2 = {};
  lob::Solve(kContext1, kRanges, &solutions1);
  lob::Solve(kContext2, kRanges, &solutions2);
  VerifySolutionDifferences(solutions1, solutions2,
                            kExpectedElevationDifference,
                            kExpectedDeflectionDifference, kInchError);
}

TEST_F(LobCoriolisTestFixture, SouthernHemisphereDeflectionEast) {
  ASSERT_NE(puut, nullptr);
  constexpr double kLatitude = -45.0;
  constexpr double kAzimuth = 90.0;  // East
  constexpr double kInchError = 0.1;
  constexpr size_t kSolutionLength = 16;
  const auto kContext1 = puut->LatitudeDeg(kLatitude).Build();
  const auto kContext2 =
      puut->LatitudeDeg(kLatitude).AzimuthDeg(kAzimuth).Build();
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0,    150,  300,  600,  900,  1200, 1500, 1800,
      2100, 2400, 2700, 3000, 4500, 6000, 7500, 9000};
  const std::array<double, kSolutionLength> kExpectedElevationDifference = {
      0.0,  0.0,  0.02, 0.08, 0.19, 0.35,  0.55,  0.8,
      1.11, 1.48, 1.91, 2.41, 6.08, 12.25, 21.54, 34.40};
  const std::array<double, kSolutionLength> kExpectedDeflectionDifference = {
      0.0,   -0.01, -0.02, -0.08, -0.19, -0.34,  -0.54,  -0.8,
      -1.11, -1.48, -1.91, -2.41, -6.07, -12.24, -21.38, -33.88};

  std::array<lob::Output, kSolutionLength> solutions1 = {};
  std::array<lob::Output, kSolutionLength> solutions2 = {};
  lob::Solve(kContext1, kRanges, &solutions1);
  lob::Solve(kContext2, kRanges, &solutions2);
  VerifySolutionDifferences(solutions1, solutions2,
                            kExpectedElevationDifference,
                            kExpectedDeflectionDifference, kInchError);
}

TEST_F(LobCoriolisTestFixture, SouthernHemisphereCoriolisDeflectionSouth) {
  ASSERT_NE(puut, nullptr);
  constexpr double kLatitude = -45.0;
  constexpr double kAzimuth = 180.0;  // South
  constexpr double kInchError = 0.1;
  constexpr size_t kSolutionLength = 16;
  const auto kContext1 = puut->LatitudeDeg(kLatitude).Build();
  const auto kContext2 =
      puut->LatitudeDeg(kLatitude).AzimuthDeg(kAzimuth).Build();
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0,    150,  300,  600,  900,  1200, 1500, 1800,
      2100, 2400, 2700, 3000, 4500, 6000, 7500, 9000};
  const std::array<double, kSolutionLength> kExpectedElevationDifference = {
      0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0,
      0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
  const std::array<double, kSolutionLength> kExpectedDeflectionDifference = {
      0.0,   -0.01, -0.02, -0.08, -0.19, -0.34,  -0.54,  -0.8,
      -1.11, -1.48, -1.92, -2.42, -6.14, -12.49, -22.12, -35.65};

  std::array<lob::Output, kSolutionLength> solutions1 = {};
  std::array<lob::Output, kSolutionLength> solutions2 = {};
  lob::Solve(kContext1, kRanges, &solutions1);
  lob::Solve(kContext2, kRanges, &solutions2);
  VerifySolutionDifferences(solutions1, solutions2,
                            kExpectedElevationDifference,
                            kExpectedDeflectionDifference, kInchError);
}

TEST_F(LobCoriolisTestFixture, SouthernHemisphereCoriolisDeflectionWest) {
  ASSERT_NE(puut, nullptr);
  constexpr double kLatitude = -45.0;
  constexpr double kAzimuth = 270.0;  // West
  constexpr double kInchError = 0.1;
  constexpr size_t kSolutionLength = 16;
  const auto kContext1 = puut->LatitudeDeg(kLatitude).Build();
  const auto kContext2 =
      puut->LatitudeDeg(kLatitude).AzimuthDeg(kAzimuth).Build();
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0,    150,  300,  600,  900,  1200, 1500, 1800,
      2100, 2400, 2700, 3000, 4500, 6000, 7500, 9000};
  const std::array<double, kSolutionLength> kExpectedElevationDifference = {
      0.0,   -0.01, -0.03, -0.09, -0.19, -0.34, -0.54,  -0.8,
      -1.11, -1.48, -1.90, -2.4,  -6.07, -12.3, -21.45, -34.4};
  const std::array<double, kSolutionLength> kExpectedDeflectionDifference = {
      0.0,   -0.01, -0.02, -0.08, -0.19, -0.34,  -0.54,  -0.8,
      -1.11, -1.48, -1.91, -2.41, -6.07, -12.24, -21.38, -33.88};

  std::array<lob::Output, kSolutionLength> solutions1 = {};
  std::array<lob::Output, kSolutionLength> solutions2 = {};
  lob::Solve(kContext1, kRanges, &solutions1);
  lob::Solve(kContext2, kRanges, &solutions2);
  VerifySolutionDifferences(solutions1, solutions2,
                            kExpectedElevationDifference,
                            kExpectedDeflectionDifference, kInchError);
}

TEST_F(LobCoriolisTestFixture, AzimuthAndLatitudeBoundsAndPartialInputs) {
  ASSERT_NE(puut, nullptr);
  constexpr double kBelowMinAzimuthDeg = -361.0;
  constexpr double kBelowMinLatitudeDeg = -91.0;
  constexpr double kValidAzimuthDeg = 45.0;
  const double kInfinity = std::numeric_limits<double>::infinity();
  const double kNaN = std::numeric_limits<double>::quiet_NaN();

  EXPECT_EQ(puut->AzimuthDeg(kInfinity).Build().error,
            lob::ErrorT::kAzimuthOOR);
  EXPECT_EQ(puut->AzimuthDeg(kBelowMinAzimuthDeg).Build().error,
            lob::ErrorT::kAzimuthOOR);

  puut->AzimuthDeg(kNaN);
  EXPECT_EQ(puut->LatitudeDeg(kInfinity).Build().error,
            lob::ErrorT::kLatitudeOOR);
  EXPECT_EQ(puut->LatitudeDeg(kBelowMinLatitudeDeg).Build().error,
            lob::ErrorT::kLatitudeOOR);

  const lob::Context kAzimuthOnly =
      puut->LatitudeDeg(kNaN).AzimuthDeg(kValidAzimuthDeg).Build();
  ASSERT_EQ(kAzimuthOnly.error, lob::ErrorT::kNone);
  EXPECT_DOUBLE_EQ(kAzimuthOnly.coriolis.sin_l, 0.0);
  EXPECT_DOUBLE_EQ(kAzimuthOnly.coriolis.cos_l_sin_a, 0.0);
  EXPECT_DOUBLE_EQ(kAzimuthOnly.coriolis.cos_l_cos_a, 0.0);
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