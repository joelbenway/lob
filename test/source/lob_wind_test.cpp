// Copyright (c) 2025  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <vector>

#include "eng_units.hpp"
#include "lob/lob.hpp"
#include "testing.hpp"

namespace tests {

struct LobWindTestFixture : public testing::Test {
  // Unit under test
  std::unique_ptr<lob::Builder> puut;

  LobWindTestFixture() : puut(nullptr) {}

  void SetUp() override {
    ASSERT_EQ(puut, nullptr);
    puut = std::make_unique<lob::Builder>();
    ASSERT_NE(puut, nullptr);

    const double kTestBC = 0.372;
    const lob::DragFunctionT kDragFunction = lob::DragFunctionT::kG1;
    const double kTestDiameter = 0.224;
    const double kTestWeight = 77.0;
    const uint16_t kTestMuzzleVelocity = 2720;
    const double kTestZeroAngle = 4.78;
    const double kTestOpticHeight = 2.5;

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

TEST_F(LobWindTestFixture, ZeroAngleSearch) {
  ASSERT_NE(puut, nullptr);
  auto input1 = puut->Build();
  const double kZeroRange = 100.0;
  auto input2 = puut->ZeroAngleMOA(std::numeric_limits<double>::quiet_NaN())
                    .ZeroDistanceYds(kZeroRange)
                    .Build();
  const double kError = 0.01;
  EXPECT_NEAR(input1.zero_angle, input2.zero_angle, kError);
}

TEST_F(LobWindTestFixture, GetSpeedOfSoundFps) {
  ASSERT_NE(puut, nullptr);
  const auto kContext = puut->Build();
  const double kExpectedFps = 1116.45;
  const double kError = 0.001;
  EXPECT_NEAR(kContext.speed_of_sound, kExpectedFps, kError);
}

TEST_F(LobWindTestFixture, SolveWithoutWind) {
  ASSERT_NE(puut, nullptr);
  constexpr lob::FpsT kVelocityError{1};
  constexpr lob::FtLbsT kEnergyError{5};
  constexpr lob::MoaT kMoaError{0.1};
  constexpr lob::InchT kInchError{0.1};
  constexpr lob::SecT kTimeOfFlightError{0.01};
  constexpr size_t kSolutionLength = 12;
  const auto kContext = puut->Build();
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0, 150, 300, 600, 900, 1200, 1500, 1800, 2100, 2400, 2700, 3000};
  const std::vector<lob::Output> kExpected = {
      {0, 1264, 2720, -2.50, 0.00, 0.000},
      {150, 1152, 2597, -0.60, 0.00, 0.056},
      {300, 1048, 2477, 0.00, 0.00, 0.116},
      {600, 863, 2248, -3.18, 0.00, 0.243},
      {900, 704, 2030, -13.26, 0.00, 0.383},
      {1200, 569, 1826, -31.81, 0.00, 0.539},
      {1500, 457, 1636, -60.85, 0.00, 0.713},
      {1800, 366, 1464, -102.90, 0.00, 0.906},
      {2100, 294, 1313, -161.26, 0.00, 1.123},
      {2400, 241, 1188, -239.80, 0.00, 1.364},
      {2700, 204, 1092, -343.02, 0.00, 1.628},
      {3000, 178, 1021, -475.39, 0.00, 1.913}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobWindTestFixture, SolveWithClockWindIII) {
  ASSERT_NE(puut, nullptr);
  const int32_t kWindSpeed = 10;
  const lob::ClockAngleT kWindHeading = lob::ClockAngleT::kIII;
  constexpr lob::FpsT kVelocityError{1};
  constexpr lob::FtLbsT kEnergyError{5};
  constexpr lob::MoaT kMoaError{0.1};
  constexpr lob::InchT kInchError{0.1};
  constexpr lob::SecT kTimeOfFlightError{0.01};
  constexpr size_t kSolutionLength = 12;
  const auto kContext =
      puut->WindSpeedMph(kWindSpeed).WindHeading(kWindHeading).Build();
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0, 150, 300, 600, 900, 1200, 1500, 1800, 2100, 2400, 2700, 3000};
  const std::vector<lob::Output> kExpected = {
      {0, 1264, 2720, -2.50, 0.00, 0.000},
      {150, 1152, 2597, -0.60, 0.23, 0.056},
      {300, 1048, 2477, 0.00, 0.93, 0.116},
      {600, 863, 2248, -3.18, 3.90, 0.243},
      {900, 704, 2030, -13.26, 9.20, 0.383},
      {1200, 569, 1826, -31.81, 17.22, 0.539},
      {1500, 457, 1636, -60.85, 28.37, 0.713},
      {1800, 366, 1464, -102.90, 43.09, 0.906},
      {2100, 294, 1313, -161.26, 61.81, 1.123},
      {2400, 241, 1188, -239.80, 84.75, 1.364},
      {2700, 204, 1092, -343.02, 111.82, 1.628},
      {3000, 178, 1021, -475.39, 142.53, 1.913}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobWindTestFixture, SolveWithClockWindIV) {
  ASSERT_NE(puut, nullptr);
  const int32_t kWindSpeed = 10;
  const lob::ClockAngleT kWindHeading = lob::ClockAngleT::kIV;
  constexpr lob::FpsT kVelocityError{1};
  constexpr lob::FtLbsT kEnergyError{5};
  constexpr lob::MoaT kMoaError{0.1};
  constexpr lob::InchT kInchError{0.1};
  constexpr lob::SecT kTimeOfFlightError{0.01};
  constexpr size_t kSolutionLength = 12;
  const auto kContext =
      puut->WindSpeedMph(kWindSpeed).WindHeading(kWindHeading).Build();
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0, 150, 300, 600, 900, 1200, 1500, 1800, 2100, 2400, 2700, 3000};
  const std::vector<lob::Output> kExpected = {
      {0, 1265, 2720.00, -2.50, 0.00, 0.000},
      {150, 1152, 2596.51, -0.60, 0.20, 0.056},
      {300, 1048, 2476.37, 0.01, 0.81, 0.116},
      {600, 862, 2245.58, -3.18, 3.38, 0.243},
      {900, 702, 2027.09, -13.28, 7.99, 0.383},
      {1200, 567, 1821.63, -31.88, 14.96, 0.540},
      {1500, 455, 1630.84, -61.02, 24.66, 0.714},
      {1800, 363, 1457.62, -103.29, 37.49, 0.908},
      {2100, 291, 1305.56, -162.02, 53.81, 1.126},
      {2400, 238, 1179.43, -241.23, 73.86, 1.368},
      {2700, 200, 1082.90, -345.49, 97.54, 1.634},
      {3000, 175, 1011.93, -479.45, 124.44, 1.922}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobWindTestFixture, SolveWithClockWindV) {
  ASSERT_NE(puut, nullptr);
  const int32_t kWindSpeed = 10;
  const lob::ClockAngleT kWindHeading = lob::ClockAngleT::kV;
  constexpr lob::FpsT kVelocityError{1};
  constexpr lob::FtLbsT kEnergyError{5};
  constexpr lob::MoaT kMoaError{0.1};
  constexpr lob::InchT kInchError{0.1};
  constexpr lob::SecT kTimeOfFlightError{0.01};
  constexpr size_t kSolutionLength = 12;
  const auto kContext =
      puut->WindSpeedMph(kWindSpeed).WindHeading(kWindHeading).Build();
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0, 150, 300, 600, 900, 1200, 1500, 1800, 2100, 2400, 2700, 3000};
  const std::vector<lob::Output> kExpected = {
      {0, 1265, 2720.00, -2.50, 0.00, 0.000},
      {150, 1152, 2596.11, -0.60, 0.11, 0.056},
      {300, 1048, 2475.60, 0.00, 0.47, 0.116},
      {600, 861, 2244.05, -3.18, 1.95, 0.243},
      {900, 701, 2024.81, -13.30, 4.62, 0.384},
      {1200, 565, 1818.60, -31.94, 8.66, 0.540},
      {1500, 453, 1627.05, -61.16, 14.28, 0.714},
      {1800, 361, 1453.09, -103.59, 21.72, 0.910},
      {2100, 289, 1300.36, -162.60, 31.19, 1.128},
      {2400, 235, 1173.71, -242.29, 42.84, 1.371},
      {2700, 198, 1076.87, -347.32, 56.60, 1.639},
      {3000, 173, 1005.75, -482.42, 72.25, 1.928}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobWindTestFixture, SolveWithClockWindVI) {
  ASSERT_NE(puut, nullptr);
  const int32_t kWindSpeed = 10;
  const lob::ClockAngleT kWindHeading = lob::ClockAngleT::kVI;
  constexpr lob::FpsT kVelocityError{1};
  constexpr lob::FtLbsT kEnergyError{5};
  constexpr lob::MoaT kMoaError{0.1};
  constexpr lob::InchT kInchError{0.1};
  constexpr lob::SecT kTimeOfFlightError{0.01};
  constexpr size_t kSolutionLength = 12;
  const auto kContext =
      puut->WindSpeedMph(kWindSpeed).WindHeading(kWindHeading).Build();
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0, 150, 300, 600, 900, 1200, 1500, 1800, 2100, 2400, 2700, 3000};
  const std::vector<lob::Output> kExpected = {
      {0, 1265, 2720.00, -2.50, 0.00, 0.000},
      {150, 1152, 2595.97, -0.60, -0.00, 0.056},
      {300, 1047, 2475.31, 0.00, -0.00, 0.116},
      {600, 860, 2243.49, -3.18, -0.00, 0.243},
      {900, 700, 2023.98, -13.31, -0.00, 0.384},
      {1200, 565, 1817.49, -31.96, -0.00, 0.540},
      {1500, 452, 1625.66, -61.21, -0.00, 0.715},
      {1800, 360, 1451.43, -103.70, -0.00, 0.910},
      {2100, 288, 1298.46, -162.82, -0.00, 1.129},
      {2400, 235, 1171.61, -242.68, -0.00, 1.373},
      {2700, 197, 1074.66, -347.99, -0.00, 1.641},
      {3000, 172, 1003.48, -483.51, -0.00, 1.930}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobWindTestFixture, SolveWithClockWindVII) {
  ASSERT_NE(puut, nullptr);
  const int32_t kWindSpeed = 10;
  const lob::ClockAngleT kWindHeading = lob::ClockAngleT::kVII;
  constexpr lob::FpsT kVelocityError{1};
  constexpr lob::FtLbsT kEnergyError{5};
  constexpr lob::MoaT kMoaError{0.1};
  constexpr lob::InchT kInchError{0.1};
  constexpr lob::SecT kTimeOfFlightError{0.01};
  constexpr size_t kSolutionLength = 12;
  const auto kContext =
      puut->WindSpeedMph(kWindSpeed).WindHeading(kWindHeading).Build();
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0, 150, 300, 600, 900, 1200, 1500, 1800, 2100, 2400, 2700, 3000};
  const std::vector<lob::Output> kExpected = {
      {0, 1265, 2720.00, -2.50, 0.00, 0.000},
      {150, 1152, 2596.11, -0.60, -0.11, 0.056},
      {300, 1048, 2475.60, 0.00, -0.47, 0.116},
      {600, 861, 2244.05, -3.18, -1.95, 0.243},
      {900, 701, 2024.81, -13.30, -4.62, 0.384},
      {1200, 565, 1818.60, -31.94, -8.66, 0.540},
      {1500, 453, 1627.05, -61.16, -14.28, 0.714},
      {1800, 361, 1453.09, -103.59, -21.72, 0.910},
      {2100, 289, 1300.36, -162.60, -31.19, 1.128},
      {2400, 235, 1173.71, -242.29, -42.84, 1.371},
      {2700, 198, 1076.87, -347.32, -56.60, 1.639},
      {3000, 173, 1005.75, -482.42, -72.25, 1.928}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobWindTestFixture, SolveWithClockWindVIII) {
  ASSERT_NE(puut, nullptr);
  const int32_t kWindSpeed = 10;
  const lob::ClockAngleT kWindHeading = lob::ClockAngleT::kVIII;
  constexpr lob::FpsT kVelocityError{1};
  constexpr lob::FtLbsT kEnergyError{5};
  constexpr lob::MoaT kMoaError{0.1};
  constexpr lob::InchT kInchError{0.1};
  constexpr lob::SecT kTimeOfFlightError{0.01};
  constexpr size_t kSolutionLength = 12;
  const auto kContext =
      puut->WindSpeedMph(kWindSpeed).WindHeading(kWindHeading).Build();
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0, 150, 300, 600, 900, 1200, 1500, 1800, 2100, 2400, 2700, 3000};
  const std::vector<lob::Output> kExpected = {
      {0, 1265, 2720.00, -2.50, 0.00, 0.000},
      {150, 1152, 2596.51, -0.60, -0.20, 0.056},
      {300, 1048, 2476.37, 0.01, -0.81, 0.116},
      {600, 862, 2245.58, -3.18, -3.38, 0.243},
      {900, 702, 2027.09, -13.28, -7.99, 0.383},
      {1200, 567, 1821.63, -31.88, -14.96, 0.540},
      {1500, 455, 1630.84, -61.02, -24.66, 0.714},
      {1800, 363, 1457.62, -103.29, -37.49, 0.908},
      {2100, 291, 1305.56, -162.02, -53.81, 1.126},
      {2400, 238, 1179.43, -241.23, -73.86, 1.368},
      {2700, 200, 1082.90, -345.49, -97.54, 1.634},
      {3000, 175, 1011.93, -479.45, -124.44, 1.922}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobWindTestFixture, SolveWithClockWindIX) {
  ASSERT_NE(puut, nullptr);
  const int32_t kWindSpeed = 10;
  const lob::ClockAngleT kWindHeading = lob::ClockAngleT::kIX;
  constexpr lob::FpsT kVelocityError{1};
  constexpr lob::FtLbsT kEnergyError{5};
  constexpr lob::MoaT kMoaError{0.1};
  constexpr lob::InchT kInchError{0.1};
  constexpr lob::SecT kTimeOfFlightError{0.01};
  constexpr size_t kSolutionLength = 12;
  const auto kContext =
      puut->WindSpeedMph(kWindSpeed).WindHeading(kWindHeading).Build();
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0, 150, 300, 600, 900, 1200, 1500, 1800, 2100, 2400, 2700, 3000};
  const std::vector<lob::Output> kExpected = {
      {0, 1264, 2720, -2.50, 0.00, 0.000},
      {150, 1152, 2597, -0.60, -0.23, 0.056},
      {300, 1048, 2477, 0.00, -0.93, 0.116},
      {600, 863, 2248, -3.18, -3.90, 0.243},
      {900, 704, 2030, -13.26, -9.20, 0.383},
      {1200, 569, 1826, -31.81, -17.22, 0.539},
      {1500, 457, 1636, -60.85, -28.37, 0.713},
      {1800, 366, 1464, -102.90, -43.09, 0.906},
      {2100, 294, 1313, -161.26, -61.81, 1.123},
      {2400, 241, 1188, -239.80, -84.75, 1.364},
      {2700, 204, 1092, -343.02, -111.82, 1.628},
      {3000, 178, 1021, -475.39, -142.53, 1.913}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobWindTestFixture, SolveWithClockWindX) {
  ASSERT_NE(puut, nullptr);
  const int32_t kWindSpeed = 10;
  const lob::ClockAngleT kWindHeading = lob::ClockAngleT::kX;
  constexpr lob::FpsT kVelocityError{1};
  constexpr lob::FtLbsT kEnergyError{5};
  constexpr lob::MoaT kMoaError{0.1};
  constexpr lob::InchT kInchError{0.1};
  constexpr lob::SecT kTimeOfFlightError{0.01};
  constexpr size_t kSolutionLength = 12;
  const auto kContext =
      puut->WindSpeedMph(kWindSpeed).WindHeading(kWindHeading).Build();
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0, 150, 300, 600, 900, 1200, 1500, 1800, 2100, 2400, 2700, 3000};
  const std::vector<lob::Output> kExpected = {
      {0, 1265, 2720.00, -2.50, 0.00, 0.000},
      {150, 1153, 2597.58, -0.60, -0.20, 0.056},
      {300, 1050, 2478.49, 0.01, -0.80, 0.116},
      {600, 865, 2249.74, -3.17, -3.36, 0.243},
      {900, 707, 2033.29, -13.23, -7.95, 0.383},
      {1200, 572, 1829.89, -31.73, -14.86, 0.538},
      {1500, 460, 1641.15, -60.64, -24.47, 0.712},
      {1800, 369, 1469.93, -102.49, -37.15, 0.905},
      {2100, 298, 1319.68, -160.46, -53.25, 1.120},
      {2400, 244, 1194.97, -238.39, -72.97, 1.360},
      {2700, 207, 1099.26, -340.62, -96.20, 1.622},
      {3000, 181, 1028.70, -471.56, -122.56, 1.905}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobWindTestFixture, SolveWithClockWindXI) {
  ASSERT_NE(puut, nullptr);
  const int32_t kWindSpeed = 10;
  const lob::ClockAngleT kWindHeading = lob::ClockAngleT::kXI;
  constexpr lob::FpsT kVelocityError{1};
  constexpr lob::FtLbsT kEnergyError{5};
  constexpr lob::MoaT kMoaError{0.1};
  constexpr lob::InchT kInchError{0.1};
  constexpr lob::SecT kTimeOfFlightError{0.01};
  constexpr size_t kSolutionLength = 12;
  const auto kContext =
      puut->WindSpeedMph(kWindSpeed).WindHeading(kWindHeading).Build();
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0, 150, 300, 600, 900, 1200, 1500, 1800, 2100, 2400, 2700, 3000};
  const std::vector<lob::Output> kExpected = {
      {0, 1265, 2720.00, -2.50, 0.00, 0.000},
      {150, 1154, 2597.97, -0.60, -0.11, 0.056},
      {300, 1051, 2479.27, 0.01, -0.46, 0.116},
      {600, 866, 2251.26, -3.16, -1.94, 0.243},
      {900, 708, 2035.56, -13.21, -4.58, 0.383},
      {1200, 574, 1832.90, -31.67, -8.56, 0.538},
      {1500, 463, 1644.91, -60.50, -14.09, 0.711},
      {1800, 372, 1474.41, -102.20, -21.38, 0.904},
      {2100, 300, 1324.82, -159.89, -30.63, 1.118},
      {2400, 246, 1200.62, -237.37, -41.94, 1.357},
      {2700, 209, 1105.21, -338.88, -55.27, 1.618},
      {3000, 183, 1034.81, -468.74, -70.37, 1.899}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobWindTestFixture, SolveWithClockWindXII) {
  ASSERT_NE(puut, nullptr);
  const int32_t kWindSpeed = 10;
  const lob::ClockAngleT kWindHeading = lob::ClockAngleT::kXII;
  constexpr lob::FpsT kVelocityError{1};
  constexpr lob::FtLbsT kEnergyError{5};
  constexpr lob::MoaT kMoaError{0.1};
  constexpr lob::InchT kInchError{0.1};
  constexpr lob::SecT kTimeOfFlightError{0.01};
  constexpr size_t kSolutionLength = 12;
  const auto kContext =
      puut->WindSpeedMph(kWindSpeed).WindHeading(kWindHeading).Build();
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0, 150, 300, 600, 900, 1200, 1500, 1800, 2100, 2400, 2700, 3000};
  const std::vector<lob::Output> kExpected = {
      {0, 1265, 2720.00, -2.50, 0.00, 0.000},
      {150, 1154, 2598.12, -0.60, 0.00, 0.056},
      {300, 1051, 2479.55, 0.01, 0.00, 0.116},
      {600, 867, 2251.82, -3.16, 0.00, 0.242},
      {900, 709, 2036.39, -13.20, 0.00, 0.383},
      {1200, 575, 1834.00, -31.65, 0.00, 0.538},
      {1500, 463, 1646.28, -60.45, 0.00, 0.711},
      {1800, 372, 1476.05, -102.09, 0.00, 0.903},
      {2100, 301, 1326.70, -159.69, 0.00, 1.118},
      {2400, 247, 1202.68, -237.00, 0.00, 1.356},
      {2700, 210, 1107.39, -338.25, 0.00, 1.616},
      {3000, 184, 1037.04, -467.72, 0.00, 1.897}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobWindTestFixture, SolveWithClockWindI) {
  ASSERT_NE(puut, nullptr);
  const int32_t kWindSpeed = 10;
  const lob::ClockAngleT kWindHeading = lob::ClockAngleT::kI;
  constexpr lob::FpsT kVelocityError{1};
  constexpr lob::FtLbsT kEnergyError{5};
  constexpr lob::MoaT kMoaError{0.1};
  constexpr lob::InchT kInchError{0.1};
  constexpr lob::SecT kTimeOfFlightError{0.01};
  constexpr size_t kSolutionLength = 12;
  const auto kContext =
      puut->WindSpeedMph(kWindSpeed).WindHeading(kWindHeading).Build();
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0, 150, 300, 600, 900, 1200, 1500, 1800, 2100, 2400, 2700, 3000};
  const std::vector<lob::Output> kExpected = {
      {0, 1265, 2720.00, -2.50, 0.00, 0.000},
      {150, 1154, 2597.97, -0.60, 0.11, 0.056},
      {300, 1051, 2479.27, 0.01, 0.46, 0.116},
      {600, 866, 2251.26, -3.16, 1.94, 0.243},
      {900, 708, 2035.56, -13.21, 4.58, 0.383},
      {1200, 574, 1832.90, -31.67, 8.56, 0.538},
      {1500, 463, 1644.91, -60.50, 14.09, 0.711},
      {1800, 372, 1474.41, -102.20, 21.38, 0.904},
      {2100, 300, 1324.82, -159.89, 30.63, 1.118},
      {2400, 246, 1200.62, -237.37, 41.94, 1.357},
      {2700, 209, 1105.21, -338.88, 55.27, 1.618},
      {3000, 183, 1034.81, -468.74, 70.37, 1.899}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobWindTestFixture, SolveWithClockWindII) {
  ASSERT_NE(puut, nullptr);
  const int32_t kWindSpeed = 10;
  const lob::ClockAngleT kWindHeading = lob::ClockAngleT::kII;
  constexpr lob::FpsT kVelocityError{1};
  constexpr lob::FtLbsT kEnergyError{5};
  constexpr lob::MoaT kMoaError{0.1};
  constexpr lob::InchT kInchError{0.1};
  constexpr lob::SecT kTimeOfFlightError{0.01};
  constexpr size_t kSolutionLength = 12;
  const auto kContext =
      puut->WindSpeedMph(kWindSpeed).WindHeading(kWindHeading).Build();
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0, 150, 300, 600, 900, 1200, 1500, 1800, 2100, 2400, 2700, 3000};
  const std::vector<lob::Output> kExpected = {
      {0, 1265, 2720.00, -2.50, 0.00, 0.000},
      {150, 1153, 2597.58, -0.60, 0.20, 0.056},
      {300, 1050, 2478.49, 0.01, 0.80, 0.116},
      {600, 865, 2249.74, -3.17, 3.36, 0.243},
      {900, 707, 2033.29, -13.23, 7.95, 0.383},
      {1200, 572, 1829.89, -31.73, 14.86, 0.538},
      {1500, 460, 1641.15, -60.64, 24.47, 0.712},
      {1800, 369, 1469.93, -102.49, 37.15, 0.905},
      {2100, 298, 1319.68, -160.46, 53.25, 1.120},
      {2400, 244, 1194.97, -238.39, 72.97, 1.360},
      {2700, 207, 1099.26, -340.62, 96.20, 1.622},
      {3000, 181, 1028.70, -471.56, 122.56, 1.905}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobWindTestFixture, SolveWithAngleWind150) {
  ASSERT_NE(puut, nullptr);
  const int32_t kWindSpeed = 20;
  const double kWindHeading = 150;
  constexpr lob::FpsT kVelocityError{1};
  constexpr lob::FtLbsT kEnergyError{5};
  constexpr lob::MoaT kMoaError{0.1};
  constexpr lob::InchT kInchError{0.1};
  constexpr lob::SecT kTimeOfFlightError{0.01};
  constexpr size_t kSolutionLength = 12;
  const auto kContext = puut->WindSpeedMph(kWindSpeed)
                            .WindHeadingDeg(kWindHeading)

                            .Build();
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0, 150, 300, 600, 900, 1200, 1500, 1800, 2100, 2400, 2700, 3000};
  const std::vector<lob::Output> kExpected = {
      {0, 1265, 2720.00, -2.50, 0.00, 0.000},
      {150, 1151, 2595.18, -0.60, 0.23, 0.056},
      {300, 1046, 2473.74, 0.00, 0.94, 0.116},
      {600, 858, 2240.41, -3.19, 3.92, 0.243},
      {900, 697, 2019.40, -13.35, 9.29, 0.384},
      {1200, 561, 1811.40, -32.08, 17.41, 0.541},
      {1500, 448, 1618.05, -61.50, 28.74, 0.716},
      {1800, 356, 1442.34, -104.31, 43.77, 0.913},
      {2100, 284, 1288.03, -164.00, 62.96, 1.133},
      {2400, 230, 1160.14, -244.85, 86.60, 1.379},
      {2700, 193, 1062.60, -351.74, 114.60, 1.650},
      {3000, 168, 991.13, -489.62, 146.46, 1.943}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobWindTestFixture, SolveWithAngleWindNegativeMagnitude) {
  ASSERT_NE(puut, nullptr);
  const int32_t kWindSpeed = -20;
  const double kWindHeading = 330;
  constexpr lob::FpsT kVelocityError{1};
  constexpr lob::FtLbsT kEnergyError{5};
  constexpr lob::MoaT kMoaError{0.1};
  constexpr lob::InchT kInchError{0.1};
  constexpr lob::SecT kTimeOfFlightError{0.01};
  constexpr size_t kSolutionLength = 12;
  const auto kContext = puut->WindSpeedMph(kWindSpeed)
                            .WindHeadingDeg(kWindHeading)

                            .Build();
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0, 150, 300, 600, 900, 1200, 1500, 1800, 2100, 2400, 2700, 3000};
  const std::vector<lob::Output> kExpected = {
      {0, 1265, 2720.00, -2.50, 0.00, 0.000},
      {150, 1151, 2595.18, -0.60, 0.23, 0.056},
      {300, 1046, 2473.74, 0.00, 0.94, 0.116},
      {600, 858, 2240.41, -3.19, 3.92, 0.243},
      {900, 697, 2019.40, -13.35, 9.29, 0.384},
      {1200, 561, 1811.40, -32.08, 17.41, 0.541},
      {1500, 448, 1618.05, -61.50, 28.74, 0.716},
      {1800, 356, 1442.34, -104.31, 43.77, 0.913},
      {2100, 284, 1288.03, -164.00, 62.96, 1.133},
      {2400, 230, 1160.14, -244.85, 86.60, 1.379},
      {2700, 193, 1062.60, -351.74, 114.60, 1.650},
      {3000, 168, 991.13, -489.62, 146.46, 1.943}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobWindTestFixture, SolveWithAngleWindNegativeAngle) {
  ASSERT_NE(puut, nullptr);
  const int32_t kWindSpeed = 20;
  const double kWindHeading = -210;
  constexpr lob::FpsT kVelocityError{1};
  constexpr lob::FtLbsT kEnergyError{5};
  constexpr lob::MoaT kMoaError{0.1};
  constexpr lob::InchT kInchError{0.1};
  constexpr lob::SecT kTimeOfFlightError{0.01};
  constexpr size_t kSolutionLength = 12;
  const auto kContext = puut->WindSpeedMph(kWindSpeed)
                            .WindHeadingDeg(kWindHeading)

                            .Build();
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0, 150, 300, 600, 900, 1200, 1500, 1800, 2100, 2400, 2700, 3000};
  const std::vector<lob::Output> kExpected = {
      {0, 1265, 2720.00, -2.50, 0.00, 0.000},
      {150, 1151, 2595.18, -0.60, 0.23, 0.056},
      {300, 1046, 2473.74, 0.00, 0.94, 0.116},
      {600, 858, 2240.41, -3.19, 3.92, 0.243},
      {900, 697, 2019.40, -13.35, 9.29, 0.384},
      {1200, 561, 1811.40, -32.08, 17.41, 0.541},
      {1500, 448, 1618.05, -61.50, 28.74, 0.716},
      {1800, 356, 1442.34, -104.31, 43.77, 0.913},
      {2100, 284, 1288.03, -164.00, 62.96, 1.133},
      {2400, 230, 1160.14, -244.85, 86.60, 1.379},
      {2700, 193, 1062.60, -351.74, 114.60, 1.650},
      {3000, 168, 991.13, -489.62, 146.46, 1.943}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST(LobWindTest, WindOriginMatchesOppositeHeadingAcrossClockAndDegrees) {
  constexpr double kTol = 1e-12;
  auto build_uniform = [](auto configure) {
    lob::Builder b;
    b.BallisticCoefficientPsi(0.5)
        .InitialVelocityFps(2800.0)
        .ZeroAngleMOA(5.0)
        .WindSpeedMph(10.0);
    configure(b);
    return b.Build();
  };

  for (uint8_t c = kLobClockAngleI; c <= kLobClockAngleXII; ++c) {
    const auto kClock = static_cast<lob::ClockAngleT>(c);
    const auto kOpposite =
        static_cast<lob::ClockAngleT>(((c - 1U + 6U) % 12U) + 1U);
    const lob::Context kOrigin =
        build_uniform([&](lob::Builder& b) { b.WindOrigin(kClock); });
    const lob::Context kHeading =
        build_uniform([&](lob::Builder& b) { b.WindHeading(kOpposite); });
    ASSERT_EQ(kOrigin.error, lob::ErrorT::kNone);
    ASSERT_EQ(kHeading.error, lob::ErrorT::kNone);
    EXPECT_NEAR(kOrigin.wind_nodes[0].x_fps, kHeading.wind_nodes[0].x_fps,
                kTol);
    EXPECT_NEAR(kOrigin.wind_nodes[0].z_fps, kHeading.wind_nodes[0].z_fps,
                kTol);
  }

  for (const double kDeg :
       {0.0, 45.0, 90.0, 180.0, 270.0, 360.0, -90.0, -180.0, -360.0}) {
    const lob::Context kOrigin =
        build_uniform([&](lob::Builder& b) { b.WindOriginDeg(kDeg); });
    const double kWrappedHeading = std::fmod(kDeg + 180.0, 360.0);
    const lob::Context kHeading = build_uniform(
        [&](lob::Builder& b) { b.WindHeadingDeg(kWrappedHeading); });
    ASSERT_EQ(kOrigin.error, lob::ErrorT::kNone) << "deg=" << kDeg;
    ASSERT_EQ(kHeading.error, lob::ErrorT::kNone) << "deg=" << kDeg;
    EXPECT_NEAR(kOrigin.wind_nodes[0].x_fps, kHeading.wind_nodes[0].x_fps,
                kTol);
    EXPECT_NEAR(kOrigin.wind_nodes[0].z_fps, kHeading.wind_nodes[0].z_fps,
                kTol);
  }

  // Last-setter-wins between Origin and Heading.
  const lob::Context kHeadingWins = build_uniform([](lob::Builder& b) {
    b.WindOrigin(lob::ClockAngleT::kXII).WindHeading(lob::ClockAngleT::kXII);
  });
  EXPECT_GT(kHeadingWins.wind_nodes[0].x_fps, 0.0);

  const lob::Context kOriginWins = build_uniform([](lob::Builder& b) {
    b.WindHeading(lob::ClockAngleT::kXII).WindOrigin(lob::ClockAngleT::kXII);
  });
  EXPECT_LT(kOriginWins.wind_nodes[0].x_fps, 0.0);

  // Null builder returns nullptr; invalid clock and out-of-range degrees error.
  EXPECT_EQ(LobBuilderWindOrigin(nullptr, kLobClockAngleXII), nullptr);
  EXPECT_EQ(LobBuilderWindOriginDeg(nullptr, 0.0), nullptr);
  EXPECT_EQ(LobBuilderWindProfileHeading(nullptr, nullptr, 0U), nullptr);
  EXPECT_EQ(build_uniform([](lob::Builder& b) {
              b.WindOrigin(static_cast<LobClockAngleT>(0U));
            }).error,
            lob::ErrorT::kWindHeadingOOR);
  EXPECT_EQ(build_uniform([](lob::Builder& b) {
              b.WindOrigin(static_cast<LobClockAngleT>(13U));
            }).error,
            lob::ErrorT::kWindHeadingOOR);
  EXPECT_EQ(
      build_uniform([](lob::Builder& b) { b.WindOriginDeg(361.0); }).error,
      lob::ErrorT::kWindHeadingOOR);
  EXPECT_EQ(
      build_uniform([](lob::Builder& b) { b.WindOriginDeg(-361.0); }).error,
      lob::ErrorT::kWindHeadingOOR);
  EXPECT_EQ(build_uniform([](lob::Builder& b) {
              b.WindOriginDeg(std::numeric_limits<double>::infinity());
            }).error,
            lob::ErrorT::kWindHeadingOOR);

  // NaN origin defaults to tailwind 0 deg (matching WindHeadingDeg(NaN)).
  const lob::Context kNanOrigin = build_uniform([](lob::Builder& b) {
    b.WindOriginDeg(std::numeric_limits<double>::quiet_NaN());
  });
  ASSERT_EQ(kNanOrigin.error, lob::ErrorT::kNone);
  EXPECT_GT(kNanOrigin.wind_nodes[0].x_fps, 0.0);
}

TEST(LobWindTest, WindProfileOriginAndResetSemantics) {
  constexpr double kTol = 1e-12;
  const std::array<LobWindPoint, 2> kOriginPts = {
      LobWindPoint{0.0, 90.0, 10.0, 5.0},
      LobWindPoint{1500.0, 0.0, 12.0, 5.0},
  };
  const std::array<LobWindPoint, 2> kHeadingPts = {
      LobWindPoint{0.0, 270.0, 10.0, 5.0},
      LobWindPoint{1500.0, 180.0, 12.0, 5.0},
  };

  lob::Builder b_origin;
  const lob::Context kOrigin = b_origin.BallisticCoefficientPsi(0.5)
                                   .InitialVelocityFps(2800.0)
                                   .ZeroAngleMOA(5.0)
                                   .RangeAngleDeg(15.0)
                                   .WindShearExponent(0.15)
                                   .WindProfile(kOriginPts)
                                   .Build();
  lob::Builder b_heading;
  const lob::Context kHeading = b_heading.BallisticCoefficientPsi(0.5)
                                    .InitialVelocityFps(2800.0)
                                    .ZeroAngleMOA(5.0)
                                    .RangeAngleDeg(15.0)
                                    .WindShearExponent(0.15)
                                    .WindProfileHeading(kHeadingPts)
                                    .Build();
  ASSERT_EQ(kOrigin.error, lob::ErrorT::kNone);
  ASSERT_EQ(kHeading.error, lob::ErrorT::kNone);
  ASSERT_EQ(kOrigin.wind_count, 2U);
  for (size_t i = 0; i < 2U; ++i) {
    EXPECT_NEAR(kOrigin.wind_nodes[i].x_fps, kHeading.wind_nodes[i].x_fps,
                kTol);
    EXPECT_NEAR(kOrigin.wind_nodes[i].y_fps, kHeading.wind_nodes[i].y_fps,
                kTol);
    EXPECT_NEAR(kOrigin.wind_nodes[i].z_fps, kHeading.wind_nodes[i].z_fps,
                kTol);
  }

  // Last-setter-wins: ProfileHeading overrides Profile; Reset clears back to
  // origin-based default.
  b_origin.WindProfileHeading(kOriginPts);
  const lob::Context kAfterProfileHeading = b_origin.Build();
  ASSERT_EQ(kAfterProfileHeading.error, lob::ErrorT::kNone);
  EXPECT_GT(kAfterProfileHeading.wind_nodes[0].z_fps, 0.0);

  // Reset clears wind_profile_uses_heading back to origin-based default.
  b_origin.WindProfileHeading(kOriginPts).Reset();
  const lob::Context kAfterReset = b_origin.BallisticCoefficientPsi(0.5)
                                       .InitialVelocityFps(2800.0)
                                       .ZeroAngleMOA(5.0)
                                       .WindProfile(kOriginPts)
                                       .Build();
  ASSERT_EQ(kAfterReset.error, lob::ErrorT::kNone);
  EXPECT_LT(kAfterReset.wind_nodes[0].z_fps, 0.0);
}

TEST(WindProfileTest, HugeFiniteAngleWrapsBeforeOffsets) {
  constexpr double kHugeDeg = 1e20;
  const double kWrapped = std::fmod(kHugeDeg, 360.0);
  const std::array<lob::WindPoint, 1> kHugePts = {
      {{0.0, kHugeDeg, 10.0, std::numeric_limits<double>::quiet_NaN()}}};
  const std::array<lob::WindPoint, 1> kWrappedPts = {
      {{0.0, kWrapped, 10.0, std::numeric_limits<double>::quiet_NaN()}}};

  const lob::Context kOriginHuge = lob::Builder()
                                       .BallisticCoefficientPsi(0.5)
                                       .InitialVelocityFps(2800.0)
                                       .ZeroAngleMOA(5.0)
                                       .WindProfile(kHugePts)
                                       .Build();
  const lob::Context kOriginWrapped = lob::Builder()
                                          .BallisticCoefficientPsi(0.5)
                                          .InitialVelocityFps(2800.0)
                                          .ZeroAngleMOA(5.0)
                                          .WindProfile(kWrappedPts)
                                          .Build();
  ASSERT_EQ(kOriginHuge.error, lob::ErrorT::kNone);
  ASSERT_EQ(kOriginWrapped.error, lob::ErrorT::kNone);
  EXPECT_NEAR(kOriginHuge.wind_nodes[0].x_fps,
              kOriginWrapped.wind_nodes[0].x_fps, 1e-12);
  EXPECT_NEAR(kOriginHuge.wind_nodes[0].z_fps,
              kOriginWrapped.wind_nodes[0].z_fps, 1e-12);

  const lob::Context kHeadingHuge = lob::Builder()
                                        .BallisticCoefficientPsi(0.5)
                                        .InitialVelocityFps(2800.0)
                                        .ZeroAngleMOA(5.0)
                                        .WindProfileHeading(kHugePts)
                                        .Build();
  const lob::Context kHeadingWrapped = lob::Builder()
                                           .BallisticCoefficientPsi(0.5)
                                           .InitialVelocityFps(2800.0)
                                           .ZeroAngleMOA(5.0)
                                           .WindProfileHeading(kWrappedPts)
                                           .Build();
  ASSERT_EQ(kHeadingHuge.error, lob::ErrorT::kNone);
  ASSERT_EQ(kHeadingWrapped.error, lob::ErrorT::kNone);
  EXPECT_NEAR(kHeadingHuge.wind_nodes[0].x_fps,
              kHeadingWrapped.wind_nodes[0].x_fps, 1e-12);
  EXPECT_NEAR(kHeadingHuge.wind_nodes[0].z_fps,
              kHeadingWrapped.wind_nodes[0].z_fps, 1e-12);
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