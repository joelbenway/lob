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

#include "constants.hpp"
#include "eng_units.hpp"
#include "helpers.hpp"
#include "lob/lob.hpp"
#include "testing.hpp"

namespace tests {

struct LobEnvTestFixture : public testing::Test {
  // Unit under test
  std::unique_ptr<lob::Builder> puut;

  LobEnvTestFixture() : puut(nullptr) {}

  void SetUp() override {
    ASSERT_EQ(puut, nullptr);
    puut = std::make_unique<lob::Builder>();
    ASSERT_NE(puut, nullptr);

    const double kTestBC = 0.232;
    const lob::DragFunctionT kDragFunction = lob::DragFunctionT::kG7;
    const double kTestDiameter = 0.308;
    const double kTestWeight = 155.0;
    const uint16_t kTestMuzzleVelocity = 2800;
    const double kTestZeroAngle = 3.66;
    const double kTestOpticHeight = 1.5;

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

TEST_F(LobEnvTestFixture, ZeroAngleSearch) {
  ASSERT_NE(puut, nullptr);
  auto input1 = puut->Build();
  const double kZeroRange = 100.0;
  auto input2 = puut->ZeroAngleMOA(std::numeric_limits<double>::quiet_NaN())
                    .ZeroDistanceYds(kZeroRange)
                    .Build();
  const double kError = 0.01;
  EXPECT_NEAR(input1.zero_angle, input2.zero_angle, kError);
}

TEST_F(LobEnvTestFixture, GetSpeedOfSoundFps) {
  ASSERT_NE(puut, nullptr);
  const auto kContext = puut->Build();
  const double kExpectedFps = 1116.45;
  const double kError = 0.001;
  EXPECT_NEAR(kContext.speed_of_sound, kExpectedFps, kError);
}

TEST_F(LobEnvTestFixture, SolveAtICAOAtmosphere) {
  ASSERT_NE(puut, nullptr);
  constexpr lob::FpsT kVelocityError(1);
  constexpr lob::FtLbsT kEnergyError(5);
  constexpr lob::MoaT kMoaError(0.1);
  constexpr lob::InchT kInchError(lob::NaN());
  constexpr lob::SecT kTimeOfFlightError(0.01);
  constexpr size_t kSolutionLength = 12;
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0, 150, 300, 600, 900, 1200, 1500, 1800, 2100, 2400, 2700, 3000};
  const std::vector<lob::Output> kExpected = {
      {0, 2696, 2800, -1.50, 0.00, 0.000, 0.0},
      {150, 2505, 2699, -0.15, 0.00, 0.055, 0.0},
      {300, 2325, 2600, 0.00, 0.00, 0.111, 0.0},
      {600, 1995, 2409, -3.64, 0.00, 0.231, 0.0},
      {900, 1703, 2225, -13.30, 0.00, 0.361, 0.0},
      {1200, 1446, 2051, -29.98, 0.00, 0.501, 0.0},
      {1500, 1220, 1883, -54.96, 0.00, 0.654, 0.0},
      {1800, 1021, 1723, -89.76, 0.00, 0.820, 0.0},
      {2100, 846, 1569, -136.31, 0.00, 1.003, 0.0},
      {2400, 694, 1421, -197.03, 0.00, 1.204, 0.0},
      {2700, 564, 1280, -275.05, 0.00, 1.426, 0.0},
      {3000, 454, 1149, -374.36, 0.00, 1.674, 0.0}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(puut->Build(), kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobEnvTestFixture, SolveWithAltitude4500ft) {
  const int32_t kAltitude = 4500;
  const auto kContext = puut->AltitudeOfFiringSiteFt(kAltitude)
                            .TemperatureDegF(lob::isa::kSeaLevelDegF)
                            .Build();
  constexpr lob::FpsT kVelocityError(1);
  constexpr lob::FtLbsT kEnergyError(5);
  constexpr lob::MoaT kMoaError(0.1);
  constexpr lob::InchT kInchError(lob::NaN());
  constexpr lob::SecT kTimeOfFlightError(0.01);
  constexpr size_t kSolutionLength = 12;
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0, 150, 300, 600, 900, 1200, 1500, 1800, 2100, 2400, 2700, 3000};
  const std::vector<lob::Output> kExpected = {
      {0, 2696, 2800, -1.50, 0.00, 0.000, 0.0},
      {150, 2533, 2714, -0.15, 0.00, 0.054, 0.0},
      {300, 2379, 2630, 0.02, 0.00, 0.111, 0.0},
      {600, 2091, 2466, -3.49, 0.00, 0.228, 0.0},
      {900, 1831, 2308, -12.72, 0.00, 0.354, 0.0},
      {1200, 1598, 2156, -28.49, 0.00, 0.488, 0.0},
      {1500, 1389, 2010, -51.76, 0.00, 0.633, 0.0},
      {1800, 1201, 1869, -83.62, 0.00, 0.787, 0.0},
      {2100, 1033, 1733, -125.48, 0.00, 0.954, 0.0},
      {2400, 882, 1602, -178.94, 0.00, 1.134, 0.0},
      {2700, 748, 1475, -245.97, 0.00, 1.329, 0.0},
      {3000, 629, 1353, -329.05, 0.00, 1.542, 0.0}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobEnvTestFixture, SolveWithTempAndAirPressure) {
  const int32_t kTemperature = 100;
  const int32_t kAirPressure = 25;
  const auto kContext =
      puut->TemperatureDegF(kTemperature).AirPressureInHg(kAirPressure).Build();
  constexpr lob::FpsT kVelocityError(1);
  constexpr lob::FtLbsT kEnergyError(5);
  constexpr lob::MoaT kMoaError(0.1);
  constexpr lob::InchT kInchError(lob::NaN());
  constexpr lob::SecT kTimeOfFlightError(0.01);
  constexpr size_t kSolutionLength = 12;
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0, 150, 300, 600, 900, 1200, 1500, 1800, 2100, 2400, 2700, 3000};
  const std::vector<lob::Output> kExpected = {
      {0, 2696, 2800, -1.50, 0.00, 0.000, 0.0},
      {150, 2544, 2720, -0.15, 0.00, 0.054, 0.0},
      {300, 2400, 2642, 0.03, 0.00, 0.110, 0.0},
      {600, 2130, 2489, -3.43, 0.00, 0.227, 0.0},
      {900, 1885, 2341, -12.50, 0.00, 0.351, 0.0},
      {1200, 1662, 2199, -27.94, 0.00, 0.484, 0.0},
      {1500, 1461, 2061, -50.56, 0.00, 0.625, 0.0},
      {1800, 1279, 1929, -81.36, 0.00, 0.775, 0.0},
      {2100, 1114, 1800, -121.56, 0.00, 0.936, 0.0},
      {2400, 965, 1675, -172.49, 0.00, 1.109, 0.0},
      {2700, 830, 1554, -235.82, 0.00, 1.295, 0.0},
      {3000, 710, 1437, -313.59, 0.00, 1.496, 0.0}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobEnvTestFixture, SolveWithBarometricPressure) {
  const int32_t kAltitude = 5'280;
  const int32_t kAirPressure = 30;
  const int32_t kTemperature = 59;
  const auto kContext = puut->AltitudeOfFiringSiteFt(kAltitude)
                            .AirPressureInHg(kAirPressure)
                            .AltitudeOfBarometerFt(0)
                            .TemperatureDegF(kTemperature)
                            .Build();
  constexpr lob::FpsT kVelocityError(1);
  constexpr lob::FtLbsT kEnergyError(5);
  constexpr lob::MoaT kMoaError(0.1);
  constexpr lob::InchT kInchError(lob::NaN());
  constexpr lob::SecT kTimeOfFlightError(0.01);
  constexpr size_t kSolutionLength = 12;
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0, 150, 300, 600, 900, 1200, 1500, 1800, 2100, 2400, 2700, 3000};
  const std::vector<lob::Output> kExpected = {
      {0, 2696, 2800, -1.50, 0.00, 0.000, 0.0},
      {150, 2537, 2716, -0.15, 0.00, 0.054, 0.0},
      {300, 2385, 2634, 0.02, 0.00, 0.110, 0.0},
      {600, 2102, 2472, -3.47, 0.00, 0.228, 0.0},
      {900, 1846, 2317, -12.66, 0.00, 0.353, 0.0},
      {1200, 1615, 2168, -28.33, 0.00, 0.487, 0.0},
      {1500, 1408, 2024, -51.41, 0.00, 0.630, 0.0},
      {1800, 1222, 1885, -83.00, 0.00, 0.784, 0.0},
      {2100, 1055, 1752, -124.38, 0.00, 0.949, 0.0},
      {2400, 905, 1622, -177.12, 0.00, 1.127, 0.0},
      {2700, 770, 1497, -243.08, 0.00, 1.320, 0.0},
      {3000, 651, 1376, -324.63, 0.00, 1.529, 0.0}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobEnvTestFixture, SolveWithPressureTempHumidity) {
  const int32_t kAirPressure = 29;
  const int32_t kTemperature = 75;
  const int32_t kRelativeHumidity = 80;
  const auto kContext = puut->AirPressureInHg(kAirPressure)
                            .TemperatureDegF(kTemperature)
                            .RelativeHumidityPercent(kRelativeHumidity)
                            .Build();
  constexpr lob::FpsT kVelocityError(1);
  constexpr lob::FtLbsT kEnergyError(5);
  constexpr lob::MoaT kMoaError(0.1);
  constexpr lob::InchT kInchError(lob::NaN());
  constexpr lob::SecT kTimeOfFlightError(0.01);
  constexpr size_t kSolutionLength = 12;
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0, 150, 300, 600, 900, 1200, 1500, 1800, 2100, 2400, 2700, 3000};
  const std::vector<lob::Output> kExpected = {
      {0, 2696, 2800, -1.50, 0.00, 0.000, 0.0},
      {150, 2516, 2705, -0.15, 0.00, 0.055, 0.0},
      {300, 2346, 2612, 0.01, 0.00, 0.111, 0.0},
      {600, 2033, 2431, -3.58, 0.00, 0.230, 0.0},
      {900, 1753, 2258, -13.06, 0.00, 0.358, 0.0},
      {1200, 1505, 2092, -29.38, 0.00, 0.496, 0.0},
      {1500, 1285, 1934, -53.64, 0.00, 0.645, 0.0},
      {1800, 1090, 1781, -87.24, 0.00, 0.807, 0.0},
      {2100, 917, 1633, -131.81, 0.00, 0.983, 0.0},
      {2400, 765, 1491, -189.49, 0.00, 1.175, 0.0},
      {2700, 632, 1355, -262.81, 0.00, 1.386, 0.0},
      {3000, 517, 1227, -355.17, 0.00, 1.619, 0.0}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const auto kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobEnvTestFixture, SolveWithWeatherStationData) {
  const double kAltitudeOfFiringSite = 5'280.0;
  const double kAirPressure = 30.0;
  const double kAltitudeOfBarometer = 0.0;
  const double kTemperature = 65.0;
  const double kAltitudeOfThermometer = 3'598.0;
  const auto kContext = puut->AltitudeOfFiringSiteFt(kAltitudeOfFiringSite)
                            .AirPressureInHg(kAirPressure)
                            .AltitudeOfBarometerFt(kAltitudeOfBarometer)
                            .TemperatureDegF(kTemperature)
                            .AltitudeOfThermometerFt(kAltitudeOfThermometer)
                            .Build();
  constexpr lob::FpsT kVelocityError(1);
  constexpr lob::FtLbsT kEnergyError(5);
  constexpr lob::MoaT kMoaError(0.1);
  constexpr lob::InchT kInchError(lob::NaN());
  constexpr lob::SecT kTimeOfFlightError(0.01);
  constexpr size_t kSolutionLength = 12;
  const std::array<uint32_t, kSolutionLength> kRanges = {
      0, 150, 300, 600, 900, 1200, 1500, 1800, 2100, 2400, 2700, 3000};
  const std::vector<lob::Output> kExpected = {
      {0, 2696, 2800, -1.50, 0.00, 0.000, 0.0},
      {150, 2537, 2716, -0.15, 0.00, 0.054, 0.0},
      {300, 2385, 2634, 0.02, 0.00, 0.110, 0.0},
      {600, 2102, 2472, -3.47, 0.00, 0.228, 0.0},
      {900, 1846, 2317, -12.66, 0.00, 0.353, 0.0},
      {1200, 1615, 2168, -28.33, 0.00, 0.487, 0.0},
      {1500, 1408, 2024, -51.41, 0.00, 0.630, 0.0},
      {1800, 1222, 1885, -83.00, 0.00, 0.784, 0.0},
      {2100, 1055, 1752, -124.38, 0.00, 0.949, 0.0},
      {2400, 905, 1622, -177.12, 0.00, 1.127, 0.0},
      {2700, 770, 1497, -243.08, 0.00, 1.320, 0.0},
      {3000, 651, 1376, -324.63, 0.00, 1.529, 0.0}};

  std::array<lob::Output, kSolutionLength> solutions = {};
  const size_t kSize = lob::Solve(kContext, kRanges, &solutions);
  EXPECT_EQ(kSize, kSolutionLength);
  VerifySolutions(solutions, kExpected,
                  {kVelocityError, kEnergyError, kMoaError, kInchError,
                   kTimeOfFlightError});
}

TEST_F(LobEnvTestFixture, BelowSeaLevelFiringSiteIncreasesDensityAndSoS) {
  constexpr double kSeaLevelFt = 0.0;
  constexpr double kBelowSeaLevelFt = -500.0;
  constexpr double kAboveSeaLevelFt = 500.0;
  constexpr uint32_t kTestRangeFt = 3000U;

  lob::Builder default_builder(*puut);
  const lob::Context kDefaultCtx = default_builder.Build();
  ASSERT_EQ(kDefaultCtx.error, lob::ErrorT::kNone);

  lob::Builder sea_builder(*puut);
  const lob::Context kSeaCtx =
      sea_builder.AltitudeOfFiringSiteFt(kSeaLevelFt).Build();
  ASSERT_EQ(kSeaCtx.error, lob::ErrorT::kNone);
  EXPECT_DOUBLE_EQ(kSeaCtx.drag_coeff, kDefaultCtx.drag_coeff);
  EXPECT_DOUBLE_EQ(kSeaCtx.speed_of_sound, kDefaultCtx.speed_of_sound);

  lob::Builder below_builder(*puut);
  const lob::Context kBelowCtx =
      below_builder.AltitudeOfFiringSiteFt(kBelowSeaLevelFt).Build();
  ASSERT_EQ(kBelowCtx.error, lob::ErrorT::kNone);
  EXPECT_GT(kBelowCtx.drag_coeff, kSeaCtx.drag_coeff);
  EXPECT_GT(kBelowCtx.speed_of_sound, kSeaCtx.speed_of_sound);

  lob::Builder above_builder(*puut);
  const lob::Context kAboveCtx =
      above_builder.AltitudeOfFiringSiteFt(kAboveSeaLevelFt).Build();
  ASSERT_EQ(kAboveCtx.error, lob::ErrorT::kNone);
  EXPECT_LT(kAboveCtx.drag_coeff, kSeaCtx.drag_coeff);
  EXPECT_LT(kAboveCtx.speed_of_sound, kSeaCtx.speed_of_sound);

  lob::Output sea_out{};
  lob::Output below_out{};
  ASSERT_EQ(lob::Solve(kSeaCtx, kTestRangeFt, &sea_out), 1U);
  ASSERT_EQ(lob::Solve(kBelowCtx, kTestRangeFt, &below_out), 1U);
  EXPECT_LT(below_out.velocity, sea_out.velocity);
}

TEST_F(LobEnvTestFixture, AltitudeBoundsAndNonFiniteAreRejected) {
  constexpr double kStrat = lob::isa::kStratosphereAltitudeFt;
  constexpr double kMarginFt = 1.0;
  const double kInfinity = std::numeric_limits<double>::infinity();
  const double kNaN = std::numeric_limits<double>::quiet_NaN();

  // Firing site altitude: open interval (-kStrat, +kStrat), NaN defaults to 0
  EXPECT_EQ(lob::Builder(*puut).AltitudeOfFiringSiteFt(kInfinity).Build().error,
            lob::ErrorT::kAltitudeOfFiringSiteOOR);
  EXPECT_EQ(
      lob::Builder(*puut).AltitudeOfFiringSiteFt(-kInfinity).Build().error,
      lob::ErrorT::kAltitudeOfFiringSiteOOR);
  EXPECT_EQ(lob::Builder(*puut).AltitudeOfFiringSiteFt(-kStrat).Build().error,
            lob::ErrorT::kAltitudeOfFiringSiteOOR);
  EXPECT_EQ(lob::Builder(*puut)
                .AltitudeOfFiringSiteFt(-kStrat - kMarginFt)
                .Build()
                .error,
            lob::ErrorT::kAltitudeOfFiringSiteOOR);
  EXPECT_EQ(lob::Builder(*puut).AltitudeOfFiringSiteFt(kStrat).Build().error,
            lob::ErrorT::kAltitudeOfFiringSiteOOR);
  EXPECT_EQ(lob::Builder(*puut)
                .AltitudeOfFiringSiteFt(-kStrat + kMarginFt)
                .Build()
                .error,
            lob::ErrorT::kNone);
  EXPECT_EQ(lob::Builder(*puut)
                .AltitudeOfFiringSiteFt(kStrat - kMarginFt)
                .Build()
                .error,
            lob::ErrorT::kNone);
  EXPECT_EQ(lob::Builder(*puut).AltitudeOfFiringSiteFt(kNaN).Build().error,
            lob::ErrorT::kNone);

  // Barometer altitude
  EXPECT_EQ(lob::Builder(*puut).AltitudeOfBarometerFt(kInfinity).Build().error,
            lob::ErrorT::kAltitudeOfBarometerOOR);
  EXPECT_EQ(lob::Builder(*puut).AltitudeOfBarometerFt(-kInfinity).Build().error,
            lob::ErrorT::kAltitudeOfBarometerOOR);
  EXPECT_EQ(lob::Builder(*puut).AltitudeOfBarometerFt(-kStrat).Build().error,
            lob::ErrorT::kAltitudeOfBarometerOOR);
  EXPECT_EQ(lob::Builder(*puut).AltitudeOfBarometerFt(kStrat).Build().error,
            lob::ErrorT::kAltitudeOfBarometerOOR);
  EXPECT_EQ(lob::Builder(*puut).AltitudeOfBarometerFt(kNaN).Build().error,
            lob::ErrorT::kNone);

  // Thermometer altitude
  EXPECT_EQ(
      lob::Builder(*puut).AltitudeOfThermometerFt(kInfinity).Build().error,
      lob::ErrorT::kAltitudeOfThermometerOOR);
  EXPECT_EQ(
      lob::Builder(*puut).AltitudeOfThermometerFt(-kInfinity).Build().error,
      lob::ErrorT::kAltitudeOfThermometerOOR);
  EXPECT_EQ(lob::Builder(*puut).AltitudeOfThermometerFt(-kStrat).Build().error,
            lob::ErrorT::kAltitudeOfThermometerOOR);
  EXPECT_EQ(lob::Builder(*puut).AltitudeOfThermometerFt(kStrat).Build().error,
            lob::ErrorT::kAltitudeOfThermometerOOR);
  EXPECT_EQ(lob::Builder(*puut).AltitudeOfThermometerFt(kNaN).Build().error,
            lob::ErrorT::kNone);
}

TEST_F(LobEnvTestFixture, HumidityBoundsAndDefaults) {
  constexpr double kZeroHumidity = 0.0;
  constexpr double kMaxHumidity = 100.0;
  constexpr double kBelowMinHumidity = -0.1;
  constexpr double kAboveMaxHumidity = 100.1;
  const double kInfinity = std::numeric_limits<double>::infinity();
  const double kNaN = std::numeric_limits<double>::quiet_NaN();

  const lob::Context kDefaultCtx = lob::Builder(*puut).Build();
  ASSERT_EQ(kDefaultCtx.error, lob::ErrorT::kNone);

  EXPECT_EQ(
      lob::Builder(*puut).RelativeHumidityPercent(kInfinity).Build().error,
      lob::ErrorT::kHumidityOOR);
  EXPECT_EQ(
      lob::Builder(*puut).RelativeHumidityPercent(-kInfinity).Build().error,
      lob::ErrorT::kHumidityOOR);
  EXPECT_EQ(lob::Builder(*puut)
                .RelativeHumidityPercent(kBelowMinHumidity)
                .Build()
                .error,
            lob::ErrorT::kHumidityOOR);
  EXPECT_EQ(lob::Builder(*puut)
                .RelativeHumidityPercent(kAboveMaxHumidity)
                .Build()
                .error,
            lob::ErrorT::kHumidityOOR);

  const lob::Context kDryCtx =
      lob::Builder(*puut).RelativeHumidityPercent(kZeroHumidity).Build();
  const lob::Context kSaturatedCtx =
      lob::Builder(*puut).RelativeHumidityPercent(kMaxHumidity).Build();
  const lob::Context kNanCtx =
      lob::Builder(*puut).RelativeHumidityPercent(kNaN).Build();
  ASSERT_EQ(kDryCtx.error, lob::ErrorT::kNone);
  ASSERT_EQ(kSaturatedCtx.error, lob::ErrorT::kNone);
  ASSERT_EQ(kNanCtx.error, lob::ErrorT::kNone);

  EXPECT_DOUBLE_EQ(kNanCtx.drag_coeff, kDefaultCtx.drag_coeff);
  EXPECT_DOUBLE_EQ(kNanCtx.speed_of_sound, kDefaultCtx.speed_of_sound);
  EXPECT_LT(kSaturatedCtx.drag_coeff, kDryCtx.drag_coeff);
  EXPECT_GT(kSaturatedCtx.speed_of_sound, kDryCtx.speed_of_sound);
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