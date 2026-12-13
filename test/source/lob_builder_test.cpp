// Copyright (c) 2025  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <utility>

#include "constants.hpp"
#include "eng_units.hpp"
#include "helpers.hpp"
#include "lob/lob.hpp"
#include "splines.hpp"
#include "tables.hpp"
#include "testing.hpp"

namespace tests {

struct BuilderTestFixture : public testing::Test {
  std::unique_ptr<lob::Builder> puut;

  BuilderTestFixture() = default;

  void SetUp() override {
    ASSERT_EQ(puut, nullptr);

    puut = std::make_unique<lob::Builder>();

    ASSERT_NE(puut, nullptr);
  }

  void TearDown() override {
    puut.reset();
    puut = nullptr;
    ASSERT_EQ(puut, nullptr);
  }
};

struct BuilderErrorTestParam {
  const char* name;
  std::function<lob::Context(lob::Builder&)> build_fn;
  lob::ErrorT expected_error;
};

class BuilderErrorTestFixture
    : public BuilderTestFixture,
      public testing::WithParamInterface<BuilderErrorTestParam> {};

struct CustomTableTestParam {
  const char* name;
  lob::DragFunctionT drag_function;
  const float* drag_table;
  double zero_angle;
};

class CustomTableTestFixture
    : public BuilderTestFixture,
      public testing::WithParamInterface<CustomTableTestParam> {};

TEST_F(BuilderTestFixture, Constructor) { ASSERT_NE(puut, nullptr); }

TEST_F(BuilderTestFixture, CopyConstructor) {
  SetupTestBuilder(*puut);
  lob::Builder copy = *puut;
  const lob::Context kVal1 = puut->Build();
  EXPECT_DOUBLE_EQ(kVal1.velocity, 2700U);
  const lob::Context kVal2 = copy.Build();
  EXPECT_DOUBLE_EQ(kVal2.velocity, 2700U);
}

TEST_F(BuilderTestFixture, MoveConstructor) {
  SetupTestBuilder(*puut);
  lob::Builder moved = std::move(*puut);
  const lob::Context kVal = moved.Build();
  EXPECT_EQ(kVal.velocity, 2700U);
}

TEST_F(BuilderTestFixture, CopyAssignmentOperator) {
  SetupTestBuilder(*puut);
  lob::Builder copy;
  copy = *puut;
  const lob::Context kVal1 = puut->Build();
  EXPECT_DOUBLE_EQ(kVal1.velocity, 2700U);
  const lob::Context kVal2 = copy.Build();
  EXPECT_DOUBLE_EQ(kVal2.velocity, 2700U);
}

TEST_F(BuilderTestFixture, MoveAssignmentOperator) {
  SetupTestBuilder(*puut);
  lob::Builder moved;
  moved = std::move(*puut);
  const lob::Context kVal = moved.Build();
  EXPECT_EQ(kVal.velocity, 2700U);
}

TEST_F(BuilderTestFixture, BuildMinimalInput) {
  const double kTestBC = 0.425;
  const uint16_t kTestMuzzleVelocity = 2700U;
  const double kTestZeroAngle = 3.84;
  const double kZeroDistance = 100.0;
  const lob::Context kResult = puut->BallisticCoefficientPsi(kTestBC)
                                   .InitialVelocityFps(kTestMuzzleVelocity)
                                   .ZeroDistanceYds(kZeroDistance)
                                   .Build();
  EXPECT_FALSE(std::isnan(kResult.speed_of_sound));
  EXPECT_EQ(kResult.velocity, kTestMuzzleVelocity);
  EXPECT_NEAR(kResult.zero_angle, kTestZeroAngle, 0.01);
  EXPECT_DOUBLE_EQ(kResult.gravity.y, -1.0 * lob::kStandardGravityFtPerSecSq);
}

TEST_F(BuilderTestFixture, BuildMissingVelocityInput) {
  const double kTestBC = 0.425;
  const double kTestZeroAngle = 3.84;
  const lob::Context kResult = puut->BallisticCoefficientPsi(kTestBC)
                                   .ZeroAngleMOA(kTestZeroAngle)
                                   .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kInitialVelocityRequired);
}

TEST_F(BuilderTestFixture, BuildMissingBCInput) {
  const uint16_t kTestMuzzleVelocity = 2700U;
  const double kTestZeroAngle = 3.84;
  const lob::Context kResult = puut->InitialVelocityFps(kTestMuzzleVelocity)
                                   .ZeroAngleMOA(kTestZeroAngle)
                                   .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kBallisticCoefficientRequired);
}

TEST_F(BuilderTestFixture, BuildMissingZeroInput) {
  const double kTestBC = 0.425;
  const uint16_t kTestMuzzleVelocity = 2700U;
  const lob::Context kResult = puut->BallisticCoefficientPsi(kTestBC)
                                   .InitialVelocityFps(kTestMuzzleVelocity)
                                   .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kLaunchAngleRequired);
}

TEST_F(BuilderTestFixture, InvalidDragFunctionIsG1) {
  const double kTestBC = 1.0;
  const uint16_t kTestMuzzleVelocity = 2500U;
  const double kTestZeroAngle = 5.59;
  // NOLINTNEXTLINE (clang-analyzer-optin.core.EnumCastOutOfRange)
  const auto kInvalidDragFunction = static_cast<lob::DragFunctionT>(0xFF);
  const lob::Context kResult =
      puut->BallisticCoefficientPsi(kTestBC)
          .BCAtmosphere(lob::AtmosphereReferenceT::kIcao)
          .BCDragFunction(kInvalidDragFunction)
          .InitialVelocityFps(kTestMuzzleVelocity)
          .ZeroAngleMOA(kTestZeroAngle)
          .Build();

  EXPECT_EQ(kResult.error, lob::ErrorT::kNone);
  EXPECT_THAT(kResult.drags, testing::ElementsAreArray(lob::spline::kG1Coefs));
}

TEST_P(CustomTableTestFixture, CustomTableMatchesDragFunction) {
  const auto& param = GetParam();
  const double kTestBC = 1.0;
  const uint16_t kTestMuzzleVelocity = 2500U;
  std::array<float, lob::dragtable::kTableSize> machs = {};
  std::array<float, lob::dragtable::kTableSize> drags = {};

  const lob::Context kResult1 =
      puut->BallisticCoefficientPsi(kTestBC)
          .BCDragFunction(param.drag_function)
          .BCAtmosphere(lob::AtmosphereReferenceT::kIcao)
          .InitialVelocityFps(kTestMuzzleVelocity)
          .ZeroAngleMOA(param.zero_angle)
          .Build();

  for (size_t i = 0; i < lob::dragtable::kTableSize; i++) {
    machs.at(i) = lob::dragtable::kMachs.at(i);
    drags.at(i) = param.drag_table[i];
  }

  const lob::Context kResult2 =
      puut->Reset()
          .BCAtmosphere(lob::AtmosphereReferenceT::kIcao)
          .InitialVelocityFps(kTestMuzzleVelocity)
          .ZeroAngleMOA(param.zero_angle)
          .BallisticCoefficientPsi(lob::NaN())
          .MachVsDragTable(machs, drags)
          .Build();

  ASSERT_EQ(kResult1.error, lob::ErrorT::kNone);
  ASSERT_EQ(kResult2.error, lob::ErrorT::kNone);
  constexpr float kRelEps = 5.0e-4F;
  constexpr float kFloor = 1.0e-3F;
  for (size_t i = 0; i < kResult1.drags.size(); i++) {
    const float kA = kResult1.drags.at(i);
    const float kB = kResult2.drags.at(i);
    const float kTol = std::max(std::fabs(kA), std::fabs(kB)) * kRelEps;
    EXPECT_NEAR(kA, kB, std::max(kTol, kFloor));
  }
}

namespace {
constexpr double kSierraGameKingBC = 0.436;
constexpr uint16_t kM70MuzzleVelocity = 3100U;
constexpr double kJackOConnorZeroYardage = 100.0;
constexpr double kJackOConnorZeroHeight = 3.0;
constexpr double kG1ZeroAngle = 5.59;
constexpr double kDefaultZeroAngle = 5.0;
constexpr double kAzimuthOORLatitude = 45.0;
constexpr double kLatitudeOORLatitude = 91.0;
constexpr double kZeroUnreachableMaximumTime = 0.05;
}  // namespace

INSTANTIATE_TEST_SUITE_P(
    CustomTableTests, CustomTableTestFixture,
    testing::Values(CustomTableTestParam{"G1", lob::DragFunctionT::kG1,
                                         lob::dragtable::kG1Drags.data(),
                                         kG1ZeroAngle},
                    CustomTableTestParam{"G2", lob::DragFunctionT::kG2,
                                         lob::dragtable::kG2Drags.data(),
                                         kDefaultZeroAngle},
                    CustomTableTestParam{"G5", lob::DragFunctionT::kG5,
                                         lob::dragtable::kG5Drags.data(),
                                         kDefaultZeroAngle},
                    CustomTableTestParam{"G6", lob::DragFunctionT::kG6,
                                         lob::dragtable::kG6Drags.data(),
                                         kDefaultZeroAngle},
                    CustomTableTestParam{"G7", lob::DragFunctionT::kG7,
                                         lob::dragtable::kG7Drags.data(),
                                         kDefaultZeroAngle},
                    CustomTableTestParam{"G8", lob::DragFunctionT::kG8,
                                         lob::dragtable::kG8Drags.data(),
                                         kDefaultZeroAngle}),
    [](const auto& test_param) { return test_param.param.name; });

TEST_F(BuilderTestFixture, JackOConnorZero) {
  const double kExpectedZeroAngle = 6.11;
  const double kError = 0.01;
  const lob::Context kJack =
      puut->BallisticCoefficientPsi(kSierraGameKingBC)
          .BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .Build();
  EXPECT_NEAR(kJack.zero_angle, kExpectedZeroAngle, kError);
}

TEST_F(BuilderTestFixture, ResetWorks) {
  const lob::Context kResult1 =
      puut->BallisticCoefficientPsi(kSierraGameKingBC)
          .BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .Build();
  EXPECT_EQ(kResult1.error, lob::ErrorT::kNone);
  const lob::Context kResult2 = puut->Reset().Build();
  EXPECT_TRUE(kResult2.error != lob::ErrorT::kNone);
}

TEST_F(BuilderTestFixture, RepeatedBuildsProduceIdenticalDrags) {
  const lob::Context kFirst =
      puut->BallisticCoefficientPsi(kSierraGameKingBC)
          .BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .Build();
  const lob::Context kSecond = puut->Build();
  ASSERT_EQ(kFirst.error, lob::ErrorT::kNone);
  ASSERT_EQ(kSecond.error, lob::ErrorT::kNone);
  for (size_t i = 0; i < kFirst.drags.size(); ++i) {
    EXPECT_FLOAT_EQ(kFirst.drags.at(i), kSecond.drags.at(i)) << "knot i=" << i;
  }
}

TEST_P(BuilderErrorTestFixture, BuilderReturnsCorrectError) {
  const auto& param = GetParam();
  const lob::Context kResult = param.build_fn(*puut);
  EXPECT_EQ(kResult.error, param.expected_error);
}

INSTANTIATE_TEST_SUITE_P(
    BuilderErrorTests, BuilderErrorTestFixture,
    testing::Values(
        BuilderErrorTestParam{
            "AirPressureOOR",
            [](lob::Builder& b) {
              return b.BallisticCoefficientPsi(kSierraGameKingBC)
                  .BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
                  .InitialVelocityFps(kM70MuzzleVelocity)
                  .ZeroDistanceYds(kJackOConnorZeroYardage)
                  .ZeroImpactHeightInches(kJackOConnorZeroHeight)
                  .AirPressureInHg(-1.0)
                  .Build();
            },
            lob::ErrorT::kAirPressureOOR},
        BuilderErrorTestParam{
            "FiringSiteAltitudeOOR",
            [](lob::Builder& b) {
              return b.BallisticCoefficientPsi(kSierraGameKingBC)
                  .BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
                  .InitialVelocityFps(kM70MuzzleVelocity)
                  .ZeroDistanceYds(kJackOConnorZeroYardage)
                  .ZeroImpactHeightInches(kJackOConnorZeroHeight)
                  .AltitudeOfFiringSiteFt(lob::isa::kStratosphereAltitudeFt + 1)
                  .Build();
            },
            lob::ErrorT::kAltitudeOfFiringSiteOOR},
        BuilderErrorTestParam{
            "BarometerAltitudeOOR",
            [](lob::Builder& b) {
              return b.BallisticCoefficientPsi(kSierraGameKingBC)
                  .BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
                  .InitialVelocityFps(kM70MuzzleVelocity)
                  .ZeroDistanceYds(kJackOConnorZeroYardage)
                  .ZeroImpactHeightInches(kJackOConnorZeroHeight)
                  .AltitudeOfFiringSiteFt(0.0)
                  .AltitudeOfBarometerFt(lob::isa::kStratosphereAltitudeFt + 1)
                  .Build();
            },
            lob::ErrorT::kAltitudeOfBarometerOOR},
        BuilderErrorTestParam{
            "ThermometerAltitudeOOR",
            [](lob::Builder& b) {
              return b.BallisticCoefficientPsi(kSierraGameKingBC)
                  .BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
                  .InitialVelocityFps(kM70MuzzleVelocity)
                  .ZeroDistanceYds(kJackOConnorZeroYardage)
                  .ZeroImpactHeightInches(kJackOConnorZeroHeight)
                  .AltitudeOfFiringSiteFt(0.0)
                  .AltitudeOfThermometerFt(lob::isa::kStratosphereAltitudeFt +
                                           1)
                  .Build();
            },
            lob::ErrorT::kAltitudeOfThermometerOOR},
        BuilderErrorTestParam{
            "AzimuthOOR",
            [](lob::Builder& b) {
              return b.BallisticCoefficientPsi(kSierraGameKingBC)
                  .BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
                  .InitialVelocityFps(kM70MuzzleVelocity)
                  .ZeroDistanceYds(kJackOConnorZeroYardage)
                  .ZeroImpactHeightInches(kJackOConnorZeroHeight)
                  .AzimuthDeg(lob::kDegreesPerTurn + 1)
                  .LatitudeDeg(kAzimuthOORLatitude)
                  .Build();
            },
            lob::ErrorT::kAzimuthOOR},
        BuilderErrorTestParam{
            "BallisticCoefficientOOR",
            [](lob::Builder& b) {
              return b.BallisticCoefficientPsi(-kSierraGameKingBC)
                  .BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
                  .InitialVelocityFps(kM70MuzzleVelocity)
                  .ZeroDistanceYds(kJackOConnorZeroYardage)
                  .ZeroImpactHeightInches(kJackOConnorZeroHeight)
                  .Build();
            },
            lob::ErrorT::kBallisticCoefficientOOR},
        BuilderErrorTestParam{
            "BaseDiameterOOR",
            [](lob::Builder& b) {
              return b.BallisticCoefficientPsi(kSierraGameKingBC)
                  .BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
                  .InitialVelocityFps(kM70MuzzleVelocity)
                  .ZeroDistanceYds(kJackOConnorZeroYardage)
                  .ZeroImpactHeightInches(kJackOConnorZeroHeight)
                  .BaseDiameterInch(-1.0)
                  .Build();
            },
            lob::ErrorT::kBaseDiameterOOR},
        BuilderErrorTestParam{
            "DiameterOOR",
            [](lob::Builder& b) {
              return b.BallisticCoefficientPsi(kSierraGameKingBC)
                  .BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
                  .InitialVelocityFps(kM70MuzzleVelocity)
                  .ZeroDistanceYds(kJackOConnorZeroYardage)
                  .ZeroImpactHeightInches(kJackOConnorZeroHeight)
                  .DiameterInch(-1.0)
                  .Build();
            },
            lob::ErrorT::kDiameterOOR},
        BuilderErrorTestParam{
            "HumidityOOR",
            [](lob::Builder& b) {
              return b.BallisticCoefficientPsi(kSierraGameKingBC)
                  .BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
                  .InitialVelocityFps(kM70MuzzleVelocity)
                  .ZeroDistanceYds(kJackOConnorZeroYardage)
                  .ZeroImpactHeightInches(kJackOConnorZeroHeight)
                  .RelativeHumidityPercent(-1.0)
                  .Build();
            },
            lob::ErrorT::kHumidityOOR},
        BuilderErrorTestParam{
            "InitialVelocityRequired",
            [](lob::Builder& b) {
              return b.BallisticCoefficientPsi(kSierraGameKingBC)
                  .BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
                  .InitialVelocityFps(0)
                  .ZeroDistanceYds(kJackOConnorZeroYardage)
                  .ZeroImpactHeightInches(kJackOConnorZeroHeight)
                  .Build();
            },
            lob::ErrorT::kInitialVelocityRequired},
        BuilderErrorTestParam{
            "LatitudeOOR",
            [](lob::Builder& b) {
              return b.BallisticCoefficientPsi(kSierraGameKingBC)
                  .BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
                  .InitialVelocityFps(kM70MuzzleVelocity)
                  .ZeroDistanceYds(kJackOConnorZeroYardage)
                  .ZeroImpactHeightInches(kJackOConnorZeroHeight)
                  .AzimuthDeg(0)
                  .LatitudeDeg(kLatitudeOORLatitude)
                  .Build();
            },
            lob::ErrorT::kLatitudeOOR},
        BuilderErrorTestParam{
            "LengthOOR",
            [](lob::Builder& b) {
              return b.BallisticCoefficientPsi(kSierraGameKingBC)
                  .BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
                  .InitialVelocityFps(kM70MuzzleVelocity)
                  .ZeroDistanceYds(kJackOConnorZeroYardage)
                  .ZeroImpactHeightInches(kJackOConnorZeroHeight)
                  .LengthInch(-1.0)
                  .Build();
            },
            lob::ErrorT::kLengthOOR},
        BuilderErrorTestParam{
            "MassOOR",
            [](lob::Builder& b) {
              return b.BallisticCoefficientPsi(kSierraGameKingBC)
                  .BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
                  .InitialVelocityFps(kM70MuzzleVelocity)
                  .ZeroDistanceYds(kJackOConnorZeroYardage)
                  .ZeroImpactHeightInches(kJackOConnorZeroHeight)
                  .MassGrains(-1.0)
                  .Build();
            },
            lob::ErrorT::kMassOOR},
        BuilderErrorTestParam{
            "MaximumTimeOOR",
            [](lob::Builder& b) {
              return b.BallisticCoefficientPsi(kSierraGameKingBC)
                  .BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
                  .InitialVelocityFps(kM70MuzzleVelocity)
                  .ZeroDistanceYds(kJackOConnorZeroYardage)
                  .ZeroImpactHeightInches(kJackOConnorZeroHeight)
                  .MaximumTime(-1.0)
                  .Build();
            },
            lob::ErrorT::kMaximumTimeOOR},
        BuilderErrorTestParam{
            "MeplatDiameterOOR",
            [](lob::Builder& b) {
              return b.BallisticCoefficientPsi(kSierraGameKingBC)
                  .BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
                  .InitialVelocityFps(kM70MuzzleVelocity)
                  .ZeroDistanceYds(kJackOConnorZeroYardage)
                  .ZeroImpactHeightInches(kJackOConnorZeroHeight)
                  .MeplatDiameterInch(-1.0)
                  .Build();
            },
            lob::ErrorT::kMeplatDiameterOOR},
        BuilderErrorTestParam{
            "NoseLengthOOR",
            [](lob::Builder& b) {
              return b.BallisticCoefficientPsi(kSierraGameKingBC)
                  .BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
                  .InitialVelocityFps(kM70MuzzleVelocity)
                  .ZeroDistanceYds(kJackOConnorZeroYardage)
                  .ZeroImpactHeightInches(kJackOConnorZeroHeight)
                  .NoseLengthInch(-1)
                  .Build();
            },
            lob::ErrorT::kNoseLengthOOR},
        BuilderErrorTestParam{
            "OgiveRtROOR",
            [](lob::Builder& b) {
              return b.BallisticCoefficientPsi(kSierraGameKingBC)
                  .BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
                  .InitialVelocityFps(kM70MuzzleVelocity)
                  .ZeroDistanceYds(kJackOConnorZeroYardage)
                  .ZeroImpactHeightInches(kJackOConnorZeroHeight)
                  .OgiveRtR(-1)
                  .Build();
            },
            lob::ErrorT::kOgiveRtROOR},
        BuilderErrorTestParam{
            "RangeAngleOOR",
            [](lob::Builder& b) {
              return b.BallisticCoefficientPsi(kSierraGameKingBC)
                  .BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
                  .InitialVelocityFps(kM70MuzzleVelocity)
                  .ZeroDistanceYds(kJackOConnorZeroYardage)
                  .ZeroImpactHeightInches(kJackOConnorZeroHeight)
                  .RangeAngleDeg(90)
                  .Build();
            },
            lob::ErrorT::kRangeAngleOOR},
        BuilderErrorTestParam{
            "TailLengthOOR",
            [](lob::Builder& b) {
              return b.BallisticCoefficientPsi(kSierraGameKingBC)
                  .BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
                  .InitialVelocityFps(kM70MuzzleVelocity)
                  .ZeroDistanceYds(kJackOConnorZeroYardage)
                  .ZeroImpactHeightInches(kJackOConnorZeroHeight)
                  .TailLengthInch(-1.0)
                  .Build();
            },
            lob::ErrorT::kTailLengthOOR},
        BuilderErrorTestParam{
            "WindHeadingOOR",
            [](lob::Builder& b) {
              return b.BallisticCoefficientPsi(kSierraGameKingBC)
                  .BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
                  .InitialVelocityFps(kM70MuzzleVelocity)
                  .ZeroDistanceYds(kJackOConnorZeroYardage)
                  .ZeroImpactHeightInches(kJackOConnorZeroHeight)
                  .WindHeadingDeg(lob::kDegreesPerTurn * 3)
                  .WindSpeedMph(10)
                  .Build();
            },
            lob::ErrorT::kWindHeadingOOR},
        BuilderErrorTestParam{
            "ZeroAngleOOR",
            [](lob::Builder& b) {
              return b.BallisticCoefficientPsi(kSierraGameKingBC)
                  .BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
                  .InitialVelocityFps(kM70MuzzleVelocity)
                  .ZeroDistanceYds(kJackOConnorZeroYardage)
                  .ZeroImpactHeightInches(kJackOConnorZeroHeight)
                  .ZeroAngleMOA(lob::MoaT(lob::DegreesT(46)).Value())
                  .Build();
            },
            lob::ErrorT::kZeroAngleOOR},
        BuilderErrorTestParam{
            "ZeroDistanceOOR",
            [](lob::Builder& b) {
              return b.BallisticCoefficientPsi(kSierraGameKingBC)
                  .BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
                  .InitialVelocityFps(kM70MuzzleVelocity)
                  .ZeroDistanceYds(-kJackOConnorZeroYardage)
                  .ZeroImpactHeightInches(kJackOConnorZeroHeight)
                  .Build();
            },
            lob::ErrorT::kZeroDistanceOOR},
        BuilderErrorTestParam{"ZeroAngleTimeout",
                              [](lob::Builder& b) {
                                return b
                                    .BallisticCoefficientPsi(kSierraGameKingBC)
                                    .InitialVelocityFps(1)
                                    .ZeroDistanceYds(10000)
                                    .Build();
                              },
                              lob::ErrorT::kZeroUnreachable},
        BuilderErrorTestParam{
            "ZeroUnreachableMaximumTime",
            [](lob::Builder& b) {
              return b.BallisticCoefficientPsi(kSierraGameKingBC)
                  .BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
                  .InitialVelocityFps(kM70MuzzleVelocity)
                  .ZeroDistanceYds(kJackOConnorZeroYardage)
                  .ZeroImpactHeightInches(kJackOConnorZeroHeight)
                  .MaximumTime(kZeroUnreachableMaximumTime)
                  .Build();
            },
            lob::ErrorT::kZeroUnreachable}),
    [](const auto& test_param) { return test_param.param.name; });

TEST_F(BuilderTestFixture, MachVsDragTableBadParamsIgnored) {
  const lob::Context kResult =
      puut->BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .MachVsDragTable(nullptr, nullptr, 0)
          .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kBallisticCoefficientRequired);
}

TEST_F(BuilderTestFixture, MachVsDragTableNarrowClamped) {
  const std::array<float, 2> kMachsLow = {0.5F, 5.0F};
  const std::array<float, 2> kDragsLow = {0.2F, 1.0F};
  const lob::Context kLow =
      puut->BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .MachVsDragTable(kMachsLow, kDragsLow)
          .Build();
  ASSERT_EQ(kLow.error, lob::ErrorT::kNone);
  {
    lob::spline::CurveView curve(lob::spline::kKnots, kLow.drags);
    EXPECT_NEAR(curve.Eval(0.0F), 0.11111111F, 1e-5F);
    EXPECT_NEAR(curve.Eval(5.0F), 1.0F, 1e-5F);
  }

  const std::array<float, 2> kMachsHigh = {0.0F, 4.0F};
  const std::array<float, 2> kDragsHigh = {0.2F, 1.0F};
  const lob::Context kHigh =
      puut->BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .MachVsDragTable(kMachsHigh, kDragsHigh)
          .Build();
  ASSERT_EQ(kHigh.error, lob::ErrorT::kNone);
  {
    lob::spline::CurveView curve(lob::spline::kKnots, kHigh.drags);
    EXPECT_NEAR(curve.Eval(0.0F), 0.2F, 1e-5F);
    EXPECT_NEAR(curve.Eval(5.0F), 1.2F, 1e-5F);
  }

  const std::array<float, 2> kMachsBoth = {1.0F, 2.0F};
  const std::array<float, 2> kDragsBoth = {0.3F, 0.6F};
  const lob::Context kBoth =
      puut->BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .MachVsDragTable(kMachsBoth, kDragsBoth)
          .Build();
  ASSERT_EQ(kBoth.error, lob::ErrorT::kNone);
  {
    lob::spline::CurveView curve(lob::spline::kKnots, kBoth.drags);
    EXPECT_NEAR(curve.Eval(0.0F), 0.0F, 1e-5F);
    EXPECT_NEAR(curve.Eval(5.0F), 1.5F, 1e-5F);
  }
}

TEST_F(BuilderTestFixture, MachVsDragTableNarrowLowExtrapolationInvalid) {
  // {0.5,5.0} with {0.0,1.0} extrapolates to Cd(0) = -0.11 -> line 237
  const std::array<float, 2> kMachs = {0.5F, 5.0F};
  const std::array<float, 2> kDrags = {0.0F, 1.0F};
  EXPECT_EQ(puut->BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
                .InitialVelocityFps(kM70MuzzleVelocity)
                .ZeroDistanceYds(kJackOConnorZeroYardage)
                .ZeroImpactHeightInches(kJackOConnorZeroHeight)
                .MachVsDragTable(kMachs, kDrags)
                .Build()
                .error,
            lob::ErrorT::kMachDragTableInvalid);
}

TEST_F(BuilderTestFixture, MachVsDragTableNarrowHighExtrapolationInvalid) {
  // {0.0,4.0} with {1.0,0.0} extrapolates to Cd(5) = -0.25 -> line 243
  const std::array<float, 2> kMachs = {0.0F, 4.0F};
  const std::array<float, 2> kDrags = {1.0F, 0.0F};
  EXPECT_EQ(puut->BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
                .InitialVelocityFps(kM70MuzzleVelocity)
                .ZeroDistanceYds(kJackOConnorZeroYardage)
                .ZeroImpactHeightInches(kJackOConnorZeroHeight)
                .MachVsDragTable(kMachs, kDrags)
                .Build()
                .error,
            lob::ErrorT::kMachDragTableInvalid);
}

TEST_F(BuilderTestFixture, MachVsDragTableInteriorKnotExtrapolationInvalid) {
  constexpr float kStartMach = 1.0F;
  constexpr float kEndMach = 5.0F;
  constexpr float kStartDrag = 0.01F;
  constexpr float kEndDrag = 1.0F;
  const std::array<float, 2> kMachs = {kStartMach, kEndMach};
  const std::array<float, 2> kDrags = {kStartDrag, kEndDrag};
  EXPECT_EQ(puut->BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
                .InitialVelocityFps(kM70MuzzleVelocity)
                .ZeroDistanceYds(kJackOConnorZeroYardage)
                .ZeroImpactHeightInches(kJackOConnorZeroHeight)
                .MachVsDragTable(kMachs, kDrags)
                .Build()
                .error,
            lob::ErrorT::kMachDragTableInvalid);
}

TEST_F(BuilderTestFixture, MachVsDragTableCoverageTooShort) {
  const std::array<float, 1> kMachs = {0.5F};
  const std::array<float, 1> kDrags = {0.0F};
  const lob::Context kResult =
      puut->BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .MachVsDragTable(kMachs, kDrags)
          .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kMachDragTableTooShort);
}

TEST_F(BuilderTestFixture, MachVsDragTableCoverageNonMonotonic) {
  const std::array<float, 3> kMachs = {0.0F, 5.0F, 5.0F};
  const std::array<float, 3> kDrags = {0.0F, 0.5F, 1.0F};
  const lob::Context kResult =
      puut->BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .MachVsDragTable(kMachs, kDrags)
          .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kMachDragTableNotMonotonic);
}

TEST_F(BuilderTestFixture, MachVsDragTableCoverageNegativeMachs) {
  const std::array<float, 2> kMachs = {-1.0F, 5.0F};
  const std::array<float, 2> kDrags = {0.5F, 1.0F};
  const lob::Context kResult =
      puut->BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .MachVsDragTable(kMachs, kDrags)
          .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kMachDragTableInvalid);
}

TEST_F(BuilderTestFixture, MachVsDragTableCoverageNegativeDrag) {
  const std::array<float, 2> kMachs = {0.0F, 5.0F};
  const std::array<float, 2> kDrags = {0.5F, -1.0F};
  const lob::Context kResult =
      puut->BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .MachVsDragTable(kMachs, kDrags)
          .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kMachDragTableInvalid);
}

TEST_F(BuilderTestFixture, MachVsDragTableCoverageNaNMachs) {
  const std::array<float, 2> kMachs = {lob::NaN<float>(), 5.0F};
  const std::array<float, 2> kDrags = {0.5F, 1.0F};
  const lob::Context kResult =
      puut->BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .MachVsDragTable(kMachs, kDrags)
          .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kMachDragTableInvalid);
}

TEST_F(BuilderTestFixture, MachVsDragTableCoverageInfiniteFirstMach) {
  const std::array<float, 2> kMachs = {std::numeric_limits<float>::infinity(),
                                       5.0F};
  const std::array<float, 2> kDrags = {0.5F, 1.0F};
  const lob::Context kResult =
      puut->BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .MachVsDragTable(kMachs, kDrags)
          .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kMachDragTableInvalid);
}

TEST_F(BuilderTestFixture, MachVsDragTableCoverageInfiniteLastMach) {
  const std::array<float, 2> kMachs = {0.0F,
                                       -std::numeric_limits<float>::infinity()};
  const std::array<float, 2> kDrags = {0.5F, 1.0F};
  const lob::Context kResult =
      puut->BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .MachVsDragTable(kMachs, kDrags)
          .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kMachDragTableInvalid);
}

TEST_F(BuilderTestFixture, MachVsDragTableCoverageNaNDrag) {
  const std::array<float, 2> kMachs = {0.0F, 5.0F};
  const std::array<float, 2> kDrags = {0.5F, lob::NaN<float>()};
  const lob::Context kResult =
      puut->BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .MachVsDragTable(kMachs, kDrags)
          .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kMachDragTableInvalid);
}

TEST_F(BuilderTestFixture, MachVsDragTableCoverageInfiniteMachs) {
  const std::array<float, 2> kMachs = {0.0F,
                                       std::numeric_limits<float>::infinity()};
  const std::array<float, 2> kDrags = {0.5F, 1.0F};
  const lob::Context kResult =
      puut->BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .MachVsDragTable(kMachs, kDrags)
          .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kMachDragTableInvalid);
}

TEST_F(BuilderTestFixture, MachVsDragTableCoverageInfiniteDrag) {
  const std::array<float, 2> kMachs = {0.0F, 5.0F};
  const std::array<float, 2> kDrags = {0.5F,
                                       std::numeric_limits<float>::infinity()};
  const lob::Context kResult =
      puut->BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .MachVsDragTable(kMachs, kDrags)
          .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kMachDragTableInvalid);
}

TEST_F(BuilderTestFixture, BCVelocityBandsConstantBcScalesG1Curve) {
  const std::array<float, 3> kFps = {2000.0F, 2500.0F, 3000.0F};
  const std::array<float, 3> kBcs = {0.250F, 0.250F, 0.250F};
  const lob::Context kResult =
      puut->BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
          .DiameterInch(0.308)
          .MassGrains(168.0)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .BCVelocityBands(kFps, kBcs)
          .Build();
  ASSERT_EQ(kResult.error, lob::ErrorT::kNone);
  const float kCurveScale =
      1.0F /
      (kBcs.front() * static_cast<float>(lob::kArmyToIcaoBcConversionFactor));
  lob::spline::CurveView curve(lob::spline::kKnots, kResult.drags);
  for (size_t i = 0; i < lob::spline::kKnotCount; ++i) {
    const float kMach = lob::spline::kKnots.at(i);
    lob::spline::CurveView ref(lob::spline::kKnots, lob::spline::kG1Coefs);
    EXPECT_NEAR(curve.Eval(kMach), ref.Eval(kMach) * kCurveScale, 1.0e-4F)
        << "knot i=" << i;
  }
}

TEST_F(BuilderTestFixture, BCVelocityBandsIcaoSkipsConversionFactor) {
  const std::array<float, 2> kFps = {2000.0F, 3000.0F};
  const std::array<float, 2> kBcs = {0.250F, 0.250F};
  const lob::Context kIcao =
      puut->BCAtmosphere(lob::AtmosphereReferenceT::kIcao)
          .DiameterInch(0.308)
          .MassGrains(168.0)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .BCVelocityBands(kFps, kBcs)
          .Build();
  ASSERT_EQ(kIcao.error, lob::ErrorT::kNone);
  const float kCurveScale = 1.0F / 0.250F;
  lob::spline::CurveView curve(lob::spline::kKnots, kIcao.drags);
  for (size_t i = 0; i < lob::spline::kKnotCount; ++i) {
    const float kMach = lob::spline::kKnots.at(i);
    lob::spline::CurveView ref(lob::spline::kKnots, lob::spline::kG1Coefs);
    EXPECT_NEAR(curve.Eval(kMach), ref.Eval(kMach) * kCurveScale, 1.0e-4F)
        << "knot i=" << i;
  }
}

TEST_F(BuilderTestFixture, BCVelocityBandsMergesAgainstSelectedDragFunction) {
  const std::array<float, 2> kFps = {2000.0F, 3000.0F};
  const std::array<float, 2> kBcs = {0.250F, 0.250F};
  const lob::Context kResult =
      puut->BCAtmosphere(lob::AtmosphereReferenceT::kIcao)
          .BCDragFunction(lob::DragFunctionT::kG7)
          .DiameterInch(0.308)
          .MassGrains(168.0)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .BCVelocityBands(kFps, kBcs)
          .Build();
  ASSERT_EQ(kResult.error, lob::ErrorT::kNone);
  const float kCurveScale = 1.0F / 0.250F;
  lob::spline::CurveView curve(lob::spline::kKnots, kResult.drags);
  for (size_t i = 0; i < lob::spline::kKnotCount; ++i) {
    const float kMach = lob::spline::kKnots.at(i);
    lob::spline::CurveView ref(lob::spline::kKnots, lob::spline::kG7Coefs);
    EXPECT_NEAR(curve.Eval(kMach), ref.Eval(kMach) * kCurveScale, 1.0e-4F)
        << "knot i=" << i;
  }
}

TEST_F(BuilderTestFixture, BCVelocityBandsNonConstantClampingAndInterpolation) {
  const std::array<float, 3> kFps = {2000.0F, 2500.0F, 3000.0F};
  const std::array<float, 3> kBcs = {0.20F, 0.30F, 0.40F};
  const lob::Context kResult =
      puut->BCAtmosphere(lob::AtmosphereReferenceT::kIcao)
          .DiameterInch(0.308)
          .MassGrains(168.0)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .BCVelocityBands(kFps, kBcs)
          .Build();
  ASSERT_EQ(kResult.error, lob::ErrorT::kNone);
  const auto kSos = static_cast<float>(kResult.speed_of_sound);
  lob::spline::CurveView curve(lob::spline::kKnots, kResult.drags);
  lob::spline::CurveView ref(lob::spline::kKnots, lob::spline::kG1Coefs);
  // Below first band: clamped to first BC (0.20)
  {
    const float kMach = 1500.0F / kSos;
    const float kExpected = ref.Eval(kMach) / 0.20F;
    EXPECT_NEAR(curve.Eval(kMach), kExpected, 1e-4F);
  }
  // Between bands: PCHIP-interpolated BC between 0.20 and 0.30
  {
    const float kMach = 2250.0F / kSos;
    const float kDragLow = ref.Eval(kMach) / 0.20F;
    const float kDragHigh = ref.Eval(kMach) / 0.30F;
    const float kDrag = curve.Eval(kMach);
    EXPECT_GT(kDrag, kDragHigh);
    EXPECT_LT(kDrag, kDragLow);
    // Exact PCHIP-based expected via retardation curve from kFps/kBcs
    // NOLINTNEXTLINE(readability-identifier-naming)
    std::array<float, 3> kMachs = {kFps[0] / kSos, kFps[1] / kSos,
                                   kFps[2] / kSos};            // NOLINT
    std::array<float, 3> kBcsPchip = {0.20F, 0.30F, 0.40F};    // NOLINT
    std::array<float, lob::spline::kCoefsSize> kScaleCoefs{};  // NOLINT
    lob::spline::MakeRetardationCoefs(kMachs.data(), kBcsPchip.data(), 3,
                                      kScaleCoefs.data());
    lob::spline::CurveView kScale(lob::spline::kKnots, kScaleCoefs);  // NOLINT
    const float kExpected = ref.Eval(kMach) * kScale.Eval(kMach);
    EXPECT_NEAR(kDrag, kExpected, 2e-3F);
  }
  // Above last band: clamped to last BC (0.40)
  {
    const float kMach = 3500.0F / kSos;
    const float kExpected = ref.Eval(kMach) / 0.40F;
    EXPECT_NEAR(curve.Eval(kMach), kExpected, 1e-4F);
  }
}

TEST_F(BuilderTestFixture, BCVelocityBandsTooShort) {
  const std::array<float, 1> kFps = {2000.0F};
  const std::array<float, 1> kBcs = {0.250F};
  const lob::Context kResult =
      puut->DiameterInch(0.308)
          .MassGrains(168.0)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .BCVelocityBands(kFps, kBcs)
          .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kBcBandsTooShort);
}

TEST_F(BuilderTestFixture, BCVelocityBandsNotMonotonic) {
  const std::array<float, 3> kFps = {2000.0F, 3000.0F, 3000.0F};
  const std::array<float, 3> kBcs = {0.250F, 0.200F, 0.150F};
  const lob::Context kResult =
      puut->DiameterInch(0.308)
          .MassGrains(168.0)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .BCVelocityBands(kFps, kBcs)
          .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kBcBandsNotMonotonic);
}

TEST_F(BuilderTestFixture, BCVelocityBandsInvalidNegativeFps) {
  const std::array<float, 2> kFps = {-1.0F, 3000.0F};
  const std::array<float, 2> kBcs = {0.250F, 0.200F};
  const lob::Context kResult =
      puut->DiameterInch(0.308)
          .MassGrains(168.0)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .BCVelocityBands(kFps, kBcs)
          .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kBcBandsInvalid);
}

TEST_F(BuilderTestFixture, BCVelocityBandsInvalidNaNbc) {
  const std::array<float, 2> kFps = {2000.0F, 3000.0F};
  const std::array<float, 2> kBcs = {0.250F, lob::NaN<float>()};
  const lob::Context kResult =
      puut->DiameterInch(0.308)
          .MassGrains(168.0)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .BCVelocityBands(kFps, kBcs)
          .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kBcBandsInvalid);
}

TEST_F(BuilderTestFixture, BCVelocityBandsInvalidInfiniteFps) {
  const std::array<float, 2> kFps = {2000.0F,
                                     std::numeric_limits<float>::infinity()};
  const std::array<float, 2> kBcs = {0.250F, 0.250F};
  const lob::Context kResult =
      puut->DiameterInch(0.308)
          .MassGrains(168.0)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .BCVelocityBands(kFps, kBcs)
          .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kBcBandsInvalid);
}

TEST_F(BuilderTestFixture, BCVelocityBandsInvalidInfiniteBc) {
  const std::array<float, 2> kFps = {2000.0F, 3000.0F};
  const std::array<float, 2> kBcs = {0.250F,
                                     std::numeric_limits<float>::infinity()};
  const lob::Context kResult =
      puut->DiameterInch(0.308)
          .MassGrains(168.0)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .BCVelocityBands(kFps, kBcs)
          .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kBcBandsInvalid);
}

TEST_F(BuilderTestFixture, BCVelocityBandsTooManyPairs) {
  constexpr size_t kPairCount = lob::spline::kKnotCount + 1;
  constexpr float kBaseFps = 1000.0F;
  constexpr float kFpsStep = 200.0F;
  constexpr float kConstantBc = 0.250F;
  std::array<float, kPairCount> fps{};
  std::array<float, kPairCount> bcs{};
  for (size_t i = 0; i < kPairCount; ++i) {
    fps.at(i) = kBaseFps + (kFpsStep * static_cast<float>(i));
    bcs.at(i) = kConstantBc;
  }
  const lob::Context kResult =
      puut->DiameterInch(0.308)
          .MassGrains(168.0)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .BCVelocityBands(fps.data(), bcs.data(), fps.size())
          .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kBcBandsInvalid);
}

TEST_F(BuilderTestFixture, BCVelocityBandsWithoutMassSucceeds) {
  const std::array<float, 2> kFps = {2000.0F, 3000.0F};
  const std::array<float, 2> kBcs = {0.250F, 0.200F};
  const lob::Context kResult =
      puut->DiameterInch(0.308)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .BCVelocityBands(kFps, kBcs)
          .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kNone);
}

TEST_F(BuilderTestFixture, BCVelocityBandsWithoutDiameterSucceeds) {
  const std::array<float, 2> kFps = {2000.0F, 3000.0F};
  const std::array<float, 2> kBcs = {0.250F, 0.200F};
  const lob::Context kResult =
      puut->MassGrains(168.0)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .BCVelocityBands(kFps, kBcs)
          .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kNone);
}

TEST_F(BuilderTestFixture, BCVelocityBandsZeroFpsRejected) {
  const std::array<float, 2> kFps = {0.0F, 3000.0F};
  const std::array<float, 2> kBcs = {0.250F, 0.200F};
  const lob::Context kResult =
      puut->DiameterInch(0.308)
          .MassGrains(168.0)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .BCVelocityBands(kFps, kBcs)
          .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kBcBandsInvalid);
}

TEST_F(BuilderTestFixture, BCVelocityBandsZeroBcRejected) {
  const std::array<float, 2> kFps = {2000.0F, 3000.0F};
  const std::array<float, 2> kBcs = {0.250F, 0.0F};
  const lob::Context kResult =
      puut->DiameterInch(0.308)
          .MassGrains(168.0)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .BCVelocityBands(kFps, kBcs)
          .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kBcBandsInvalid);
}

TEST_F(BuilderTestFixture, BCVelocityBandsMachRangeExceedsDomain) {
  const std::array<float, 2> kFps = {2000.0F, 7000.0F};
  const std::array<float, 2> kBcs = {0.250F, 0.200F};
  const lob::Context kResult =
      puut->DiameterInch(0.308)
          .MassGrains(168.0)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .BCVelocityBands(kFps, kBcs)
          .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kBcBandsInvalid);
}

TEST_F(BuilderTestFixture, BCVelocityBandsMaxPairs) {
  constexpr size_t kPairCount = lob::spline::kKnotCount;
  constexpr float kBaseFps = 1000.0F;
  constexpr float kFpsStep = 200.0F;
  constexpr float kConstantBc = 0.250F;
  std::array<float, kPairCount> fps{};
  std::array<float, kPairCount> bcs{};
  for (size_t i = 0; i < kPairCount; ++i) {
    fps.at(i) = kBaseFps + (kFpsStep * static_cast<float>(i));
    bcs.at(i) = kConstantBc;
  }
  const lob::Context kResult =
      puut->DiameterInch(0.308)
          .MassGrains(168.0)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .BCVelocityBands(fps, bcs)
          .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kNone);
}

TEST_F(BuilderTestFixture, BCVelocityBandsDragFunctionOrderIndependent) {
  const std::array<float, 2> kFps = {2000.0F, 3000.0F};
  const std::array<float, 2> kBcs = {0.250F, 0.250F};
  const lob::Context kResult =
      puut->BCAtmosphere(lob::AtmosphereReferenceT::kIcao)
          .DiameterInch(0.308)
          .MassGrains(168.0)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .BCVelocityBands(kFps, kBcs)
          .BCDragFunction(lob::DragFunctionT::kG7)
          .Build();
  ASSERT_EQ(kResult.error, lob::ErrorT::kNone);
  const float kCurveScale = 1.0F / 0.250F;
  lob::spline::CurveView curve(lob::spline::kKnots, kResult.drags);
  for (size_t i = 0; i < lob::spline::kKnotCount; ++i) {
    const float kMach = lob::spline::kKnots.at(i);
    lob::spline::CurveView ref(lob::spline::kKnots, lob::spline::kG7Coefs);
    EXPECT_NEAR(curve.Eval(kMach), ref.Eval(kMach) * kCurveScale, 1.0e-4F)
        << "knot i=" << i;
  }
}

TEST_F(BuilderTestFixture, BCVelocityBandsLastCallWins) {
  const std::array<float, 2> kMachs = {0.0F, 5.0F};
  const std::array<float, 2> kDrags = {0.5F, 0.2F};
  const std::array<float, 2> kFps = {2000.0F, 3000.0F};
  const std::array<float, 2> kBcs = {0.250F, 0.250F};
  const lob::Context kResult =
      puut->BCAtmosphere(lob::AtmosphereReferenceT::kIcao)
          .DiameterInch(0.308)
          .MassGrains(168.0)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .MachVsDragTable(kMachs, kDrags)
          .BCVelocityBands(kFps, kBcs)
          .Build();
  ASSERT_EQ(kResult.error, lob::ErrorT::kNone);
  const float kCurveScale = 1.0F / 0.250F;
  lob::spline::CurveView curve(lob::spline::kKnots, kResult.drags);
  for (size_t i = 0; i < lob::spline::kKnotCount; ++i) {
    const float kMach = lob::spline::kKnots.at(i);
    lob::spline::CurveView ref(lob::spline::kKnots, lob::spline::kG1Coefs);
    EXPECT_NEAR(curve.Eval(kMach), ref.Eval(kMach) * kCurveScale, 1.0e-4F)
        << "knot i=" << i;
  }
}

TEST_F(BuilderTestFixture, MachVsDragTableLastCallWins) {
  const std::array<float, 2> kMachs = {0.0F, 5.0F};
  const std::array<float, 2> kDrags = {0.5F, 0.2F};
  const std::array<float, 2> kFps = {2000.0F, 3000.0F};
  const std::array<float, 2> kBcs = {0.250F, 0.250F};
  const lob::Context kResult =
      puut->BCAtmosphere(lob::AtmosphereReferenceT::kIcao)
          .DiameterInch(0.308)
          .MassGrains(168.0)
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .BCVelocityBands(kFps, kBcs)
          .MachVsDragTable(kMachs, kDrags)
          .Build();
  ASSERT_EQ(kResult.error, lob::ErrorT::kNone);
  lob::spline::CurveView curve(lob::spline::kKnots, kResult.drags);
  EXPECT_NEAR(curve.Eval(0.0F), 0.5F, 1e-4F);
  EXPECT_NEAR(curve.Eval(5.0F), 0.2F, 1e-4F);
  lob::spline::CurveView ref(lob::spline::kKnots, lob::spline::kG1Coefs);
  EXPECT_NE(curve.Eval(2.0F), ref.Eval(2.0F) / 0.250F);
}

TEST_F(BuilderTestFixture, ResetClearsBcBands) {
  constexpr double kDiameter = 0.308;
  constexpr double kMass = 168.0;
  const std::array<float, 2> kFps = {2000.0F, 3000.0F};
  const std::array<float, 2> kBcs = {0.250F, 0.250F};
  puut->BCAtmosphere(lob::AtmosphereReferenceT::kIcao)
      .DiameterInch(kDiameter)
      .MassGrains(kMass)
      .BCVelocityBands(kFps, kBcs)
      .Reset();
  const lob::Context kResult =
      puut->BallisticCoefficientPsi(static_cast<double>(kBcs.front()))
          .InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .Build();
  ASSERT_EQ(kResult.error, lob::ErrorT::kNone);
  lob::spline::CurveView curve(lob::spline::kKnots, kResult.drags);
  for (size_t i = 0; i < lob::spline::kKnotCount; ++i) {
    const float kMach = lob::spline::kKnots.at(i);
    lob::spline::CurveView ref(lob::spline::kKnots, lob::spline::kG1Coefs);
    EXPECT_NEAR(curve.Eval(kMach),
                ref.Eval(kMach) /
                    (kBcs.front() *
                     static_cast<float>(lob::kArmyToIcaoBcConversionFactor)),
                1.0e-6F)
        << "knot i=" << i;
  }
}

TEST_F(BuilderTestFixture, BCVelocityBandsErrorPrecedence) {
  const std::array<float, 3> kFps = {2000.0F, 3000.0F, 3000.0F};
  const std::array<float, 3> kBcs = {0.250F, 0.200F, 0.150F};
  const lob::Context kResult =
      puut->InitialVelocityFps(kM70MuzzleVelocity)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .BCVelocityBands(kFps, kBcs)
          .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kBcBandsNotMonotonic);
}

TEST_F(BuilderTestFixture, BCVelocityBandsMatchesSingleBcJump) {
  const std::array<float, 3> kFps = {2000.0F, 2500.0F, 3000.0F};
  const std::array<float, 3> kBcs = {0.308F, 0.308F, 0.308F};
  const lob::Context kSingle =
      puut->BallisticCoefficientPsi(0.308)
          .BCDragFunction(lob::DragFunctionT::kG7)
          .BCAtmosphere(lob::AtmosphereReferenceT::kIcao)
          .DiameterInch(0.338)
          .MassGrains(250.0)
          .LengthInch(1.471)
          .MeplatDiameterInch(0.069)
          .BaseDiameterInch(0.276)
          .NoseLengthInch(0.748)
          .TailLengthInch(0.257)
          .OgiveRtR(0.99)
          .TwistInchesPerTurn(11.0)
          .InitialVelocityFps(3071U)
          .OpticHeightInches(2.0)
          .ZeroAngleMOA(6.53)
          .WindSpeedMph(15.0)
          .WindHeading(lob::ClockAngleT::kIX)
          .Build();
  puut->Reset();
  const lob::Context kBands =
      puut->BCDragFunction(lob::DragFunctionT::kG7)
          .BCAtmosphere(lob::AtmosphereReferenceT::kIcao)
          .DiameterInch(0.338)
          .MassGrains(250.0)
          .LengthInch(1.471)
          .MeplatDiameterInch(0.069)
          .BaseDiameterInch(0.276)
          .NoseLengthInch(0.748)
          .TailLengthInch(0.257)
          .OgiveRtR(0.99)
          .TwistInchesPerTurn(11.0)
          .InitialVelocityFps(3071U)
          .OpticHeightInches(2.0)
          .ZeroAngleMOA(6.53)
          .WindSpeedMph(15.0)
          .WindHeading(lob::ClockAngleT::kIX)
          .BCVelocityBands(kFps, kBcs)
          .Build();
  ASSERT_EQ(kSingle.error, lob::ErrorT::kNone);
  ASSERT_EQ(kBands.error, lob::ErrorT::kNone);
  EXPECT_NEAR(kBands.aerodynamic_jump, kSingle.aerodynamic_jump, 0.02);
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity)
TEST_F(BuilderTestFixture,
       BCVelocityBandsConstantBcMatchesSingleBallisticCoefficient) {
  const std::array<float, 5> kFps = {1250.0F, 1750.0F, 2250.0F, 2750.0F,
                                     3250.0F};
  const std::array<float, 5> kBcs = {0.308F, 0.308F, 0.308F, 0.308F, 0.308F};
  const lob::Context kSingle =
      puut->BallisticCoefficientPsi(0.308)
          .BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
          .DiameterInch(0.308)
          .MassGrains(168.0)
          .InitialVelocityFps(2800U)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .Build();
  puut->Reset();
  const lob::Context kBands =
      puut->BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
          .DiameterInch(0.308)
          .MassGrains(168.0)
          .InitialVelocityFps(2800U)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .BCVelocityBands(kFps, kBcs)
          .Build();
  ASSERT_EQ(kSingle.error, lob::ErrorT::kNone);
  ASSERT_EQ(kBands.error, lob::ErrorT::kNone);
  constexpr size_t kNumRanges = 6;
  const std::array<uint32_t, kNumRanges> kRanges = {100U, 300U,  600U,
                                                    900U, 1200U, 1500U};
  std::array<lob::Output, kNumRanges> single_out = {};
  std::array<lob::Output, kNumRanges> bands_out = {};
  ASSERT_EQ(lob::Solve(kSingle, kRanges.data(), single_out.data(), kNumRanges),
            kNumRanges);
  ASSERT_EQ(lob::Solve(kBands, kRanges.data(), bands_out.data(), kNumRanges),
            kNumRanges);
  for (size_t i = 0; i < kNumRanges; ++i) {
    EXPECT_NEAR(bands_out.at(i).elevation, single_out.at(i).elevation, 0.01)
        << "range=" << kRanges.at(i);
  }
  const lob::Context kBandsAgain = puut->Build();
  ASSERT_EQ(kBandsAgain.error, lob::ErrorT::kNone);
  EXPECT_EQ(kBandsAgain.drags, kBands.drags);
}

TEST_F(BuilderTestFixture,
       BCVelocityBandsConstantBcDragsMatchSingleBallisticCoefficient) {
  const std::array<float, 5> kFps = {1250.0F, 1750.0F, 2250.0F, 2750.0F,
                                     3250.0F};
  const std::array<float, 5> kBcs = {0.308F, 0.308F, 0.308F, 0.308F, 0.308F};
  const lob::Context kSingle =
      puut->BallisticCoefficientPsi(0.308)
          .BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
          .DiameterInch(0.308)
          .MassGrains(168.0)
          .InitialVelocityFps(2800U)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .Build();
  puut->Reset();
  const lob::Context kBands =
      puut->BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
          .DiameterInch(0.308)
          .MassGrains(168.0)
          .InitialVelocityFps(2800U)
          .ZeroDistanceYds(kJackOConnorZeroYardage)
          .ZeroImpactHeightInches(kJackOConnorZeroHeight)
          .BCVelocityBands(kFps, kBcs)
          .Build();
  ASSERT_EQ(kSingle.error, lob::ErrorT::kNone);
  ASSERT_EQ(kBands.error, lob::ErrorT::kNone);
  lob::spline::CurveView single_curve(lob::spline::kKnots, kSingle.drags);
  lob::spline::CurveView bands_curve(lob::spline::kKnots, kBands.drags);
  for (size_t i = 0; i < lob::spline::kKnotCount; ++i) {
    EXPECT_NEAR(bands_curve.Eval(lob::spline::kKnots.at(i)),
                single_curve.Eval(lob::spline::kKnots.at(i)), 1.0e-6F)
        << "knot i=" << i;
  }
}

TEST_F(BuilderTestFixture, StepSize) {
  const lob::Context kResult = puut->StepSize(12U).Build();
  EXPECT_EQ(kResult.step_size, 12U);
}

TEST_F(BuilderTestFixture, RangeAngleDeg) {
  const double kError = 1E-6;
  const lob::Context kResult =
      puut->BallisticCoefficientPsi(0.400)
          .BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
          .InitialVelocityFps(3000U)
          .ZeroAngleMOA(5.0)
          .RangeAngleDeg(-5.0)
          .Build();
  const double kGravityFpsps = -lob::kStandardGravityFtPerSecSq;
  const double kExpectedGravityX =
      kGravityFpsps * std::sin(lob::RadiansT(lob::DegreesT(-5.0)).Value());
  const double kExpectedGravityY =
      kGravityFpsps * std::cos(lob::RadiansT(lob::DegreesT(-5.0)).Value());
  EXPECT_NEAR(kResult.gravity.x, kExpectedGravityX, kError);
  EXPECT_NEAR(kResult.gravity.y, kExpectedGravityY, kError);
}

TEST_F(BuilderTestFixture, WindSpeedsAreEquivalent) {
  const double kError = 1E-6;
  const lob::Context kResult1 =
      puut->BallisticCoefficientPsi(0.400)
          .BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
          .InitialVelocityFps(3000U)
          .ZeroAngleMOA(5.0)
          .WindHeadingDeg(45)
          .WindSpeedMph(10)
          .Build();

  const lob::Context kResult2 =
      puut->BallisticCoefficientPsi(0.400)
          .BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
          .InitialVelocityFps(3000U)
          .ZeroAngleMOA(5.0)
          .WindHeadingDeg(45)
          .WindSpeedFps(14.6666667)
          .Build();
  EXPECT_NEAR(kResult1.wind_nodes.at(0).x_fps, kResult2.wind_nodes.at(0).x_fps,
              kError);
  EXPECT_NEAR(kResult1.wind_nodes.at(0).z_fps, kResult2.wind_nodes.at(0).z_fps,
              kError);
}

TEST_F(BuilderTestFixture, ReadmeMinimalExampleProducesExpectedOutput) {
  const lob::Context kCtx = lob::Builder()
                                .BallisticCoefficientPsi(0.425)
                                .InitialVelocityFps(2700)
                                .ZeroDistanceYds(100.0)
                                .Build();
  ASSERT_EQ(kCtx.error, lob::ErrorT::kNone);

  constexpr size_t kNumRanges = 7;
  const std::array<uint32_t, kNumRanges> kRanges = {0U,    300U,  600U, 900U,
                                                    1200U, 1500U, 1800U};
  std::array<lob::Output, kNumRanges> out = {};
  const size_t kCount =
      lob::Solve(kCtx, kRanges.data(), out.data(), kNumRanges);
  ASSERT_EQ(kCount, kNumRanges);

  const std::array<double, kNumRanges> kExpected = {
      -1.50, 0.00, -4.15, -15.01, -33.91, -62.50, -102.85};
  for (size_t i = 0; i < kNumRanges; i++) {
    EXPECT_NEAR(out.at(i).elevation, kExpected.at(i), 0.005)
        << "range=" << kRanges.at(i);
  }
}

TEST_F(BuilderTestFixture, ReadmeExampleIsValid) {
  const lob::Context kSolverInput =
      lob::Builder()
          .BallisticCoefficientPsi(0.214)
          .BCAtmosphere(lob::AtmosphereReferenceT::kIcao)
          .BCDragFunction(lob::DragFunctionT::kG7)
          .DiameterInch(0.308)
          .LengthInch(1.131)
          .MassGrains(155.0)
          .InitialVelocityFps(2800)
          .ZeroAngleMOA(4.62)
          .OpticHeightInches(2.5)
          .TwistInchesPerTurn(10.0)
          .AirPressureInHg(30.3)
          .TemperatureDegF(63.1)
          .RelativeHumidityPercent(77.0)
          .WindHeading(lob::ClockAngleT::kIII)
          .WindSpeedMph(5.0)
          .LatitudeDeg(43.04)
          .AzimuthDeg(180.0)
          .Build();
  EXPECT_EQ(kSolverInput.error, lob::ErrorT::kNone);
}

TEST_F(BuilderTestFixture, SplineCoefficientsRoundTrip) {
  const lob::Context kSrc = lob::Builder()
                                .BallisticCoefficientPsi(0.5)
                                .InitialVelocityFps(2800)
                                .ZeroAngleMOA(5.0)
                                .Build();
  ASSERT_EQ(kSrc.error, lob::ErrorT::kNone);
  const lob::Context kDst = lob::Builder()
                                .SplineCoefficients(kSrc.drags.data())
                                .InitialVelocityFps(2800)
                                .ZeroAngleMOA(5.0)
                                .Build();
  ASSERT_EQ(kDst.error, lob::ErrorT::kNone);
  EXPECT_EQ(kDst.drags, kSrc.drags);
  const uint32_t kRange = 3000U;
  lob::Output kOutSrc{};  // NOLINT
  lob::Output kOutDst{};  // NOLINT
  ASSERT_EQ(lob::Solve(kSrc, kRange, &kOutSrc), 1U);
  ASSERT_EQ(lob::Solve(kDst, kRange, &kOutDst), 1U);
  EXPECT_DOUBLE_EQ(kOutSrc.elevation, kOutDst.elevation);
  EXPECT_EQ(kOutSrc.velocity, kOutDst.velocity);
}

TEST_F(BuilderTestFixture, SplineCoefficientsArrayOverload) {
  const lob::Context kSrc = lob::Builder()
                                .BallisticCoefficientPsi(0.45)
                                .InitialVelocityFps(2700)
                                .ZeroAngleMOA(4.0)
                                .Build();
  ASSERT_EQ(kSrc.error, lob::ErrorT::kNone);
  std::array<float, lob::kLobCoeffsSize> arr{};
  std::copy(kSrc.drags.begin(), kSrc.drags.end(), arr.begin());
  const lob::Context kDst = lob::Builder()
                                .SplineCoefficients(arr)
                                .InitialVelocityFps(2700)
                                .ZeroAngleMOA(4.0)
                                .Build();
  EXPECT_EQ(kDst.error, lob::ErrorT::kNone);
  EXPECT_EQ(kDst.drags, arr);
}

TEST_F(BuilderTestFixture, SplineCoefficientsInvalidNonFinite) {
  std::array<float, lob::kLobCoeffsSize> bad{};
  bad.fill(1.0F);
  bad[5] = std::numeric_limits<float>::quiet_NaN();  // NOLINT
  const lob::Context kBad = lob::Builder()
                                .SplineCoefficients(bad.data())
                                .InitialVelocityFps(2800)
                                .ZeroAngleMOA(5.0)  // NOLINT
                                .Build();
  EXPECT_EQ(kBad.error, lob::ErrorT::kSplineCoefsInvalid);

  std::array<float, lob::kLobCoeffsSize> inf{};
  inf.fill(1.0F);
  inf[10] = std::numeric_limits<float>::infinity();  // NOLINT
  const lob::Context kInfinite = lob::Builder()
                                     .SplineCoefficients(inf.data())
                                     .InitialVelocityFps(2800)
                                     .ZeroAngleMOA(5.0)
                                     .Build();
  EXPECT_EQ(kInfinite.error, lob::ErrorT::kSplineCoefsInvalid);
}

TEST_F(BuilderTestFixture, SplineCoefficientsNegativeKnot) {
  constexpr float kBaseDrag = 0.5F;
  constexpr float kNegativeDragLow = -0.1F;
  constexpr float kNegativeDragHigh = -0.2F;
  constexpr uint16_t kVelocityFps = 2800U;
  constexpr double kZeroAngle = 5.0;
  constexpr auto kLastSegmentKnotIdx = static_cast<size_t>(4 * 14);

  std::array<float, lob::kLobCoeffsSize> bad{};
  bad.fill(kBaseDrag);
  bad[0] = kNegativeDragLow;
  const lob::Context kBadLow = lob::Builder()
                                   .SplineCoefficients(bad.data())
                                   .InitialVelocityFps(kVelocityFps)
                                   .ZeroAngleMOA(kZeroAngle)
                                   .Build();
  EXPECT_EQ(kBadLow.error, lob::ErrorT::kSplineCoefsInvalid);

  bad.fill(kBaseDrag);
  bad[kLastSegmentKnotIdx] = kNegativeDragHigh;
  const lob::Context kBadHigh = lob::Builder()
                                    .SplineCoefficients(bad.data())
                                    .InitialVelocityFps(kVelocityFps)
                                    .ZeroAngleMOA(kZeroAngle)
                                    .Build();
  EXPECT_EQ(kBadHigh.error, lob::ErrorT::kSplineCoefsInvalid);
}

TEST_F(BuilderTestFixture, SplineCoefficientsLastCallWins) {
  const lob::Context kSrc = lob::Builder()
                                .BallisticCoefficientPsi(0.5)
                                .InitialVelocityFps(2800)
                                .ZeroAngleMOA(5.0)
                                .Build();
  ASSERT_EQ(kSrc.error, lob::ErrorT::kNone);
  const std::array<float, 2> kMachs = {0.0F, 5.0F};
  const std::array<float, 2> kDrags = {0.5F, 0.2F};
  const std::array<float, 2> kFps = {2000.0F, 3000.0F};
  const std::array<float, 2> kBcs = {0.25F, 0.25F};

  const lob::Context kBandsLast = lob::Builder()
                                      .SplineCoefficients(kSrc.drags.data())
                                      .BCVelocityBands(kFps, kBcs)
                                      .InitialVelocityFps(2800)
                                      .ZeroAngleMOA(5.0)
                                      .DiameterInch(0.308)
                                      .MassGrains(168.0)
                                      .Build();
  const lob::Context kNativeLast = lob::Builder()
                                       .BCVelocityBands(kFps, kBcs)
                                       .SplineCoefficients(kSrc.drags.data())
                                       .InitialVelocityFps(2800)
                                       .ZeroAngleMOA(5.0)
                                       .Build();
  ASSERT_EQ(kBandsLast.error, lob::ErrorT::kNone);
  ASSERT_EQ(kNativeLast.error, lob::ErrorT::kNone);
  EXPECT_NE(kBandsLast.drags, kNativeLast.drags);
  EXPECT_EQ(kNativeLast.drags, kSrc.drags);

  const lob::Context kTableLast = lob::Builder()
                                      .SplineCoefficients(kSrc.drags.data())
                                      .MachVsDragTable(kMachs, kDrags)
                                      .InitialVelocityFps(2800)
                                      .ZeroAngleMOA(5.0)
                                      .Build();
  EXPECT_NE(kTableLast.drags, kSrc.drags);
}

TEST_F(BuilderTestFixture, SplineCoefficientsNullPreservesExisting) {
  const lob::Context kResult = puut->SplineCoefficients(nullptr)
                                   .InitialVelocityFps(2800)
                                   .ZeroAngleMOA(5.0)
                                   .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kBallisticCoefficientRequired);

  const lob::Context kSrc = lob::Builder()
                                .BallisticCoefficientPsi(0.5)
                                .InitialVelocityFps(2800)
                                .ZeroAngleMOA(5.0)
                                .Build();
  ASSERT_EQ(kSrc.error, lob::ErrorT::kNone);
  const lob::Context kPreserved = puut->Reset()
                                      .BallisticCoefficientPsi(0.5)
                                      .InitialVelocityFps(2800)
                                      .ZeroAngleMOA(5.0)
                                      .SplineCoefficients(kSrc.drags.data())
                                      .SplineCoefficients(nullptr)
                                      .Build();
  EXPECT_EQ(kPreserved.error, lob::ErrorT::kNone);
  EXPECT_EQ(kPreserved.drags, kSrc.drags);
}

TEST_F(BuilderTestFixture, SplineCoefficientsResetClears) {
  const lob::Context kSrc = lob::Builder()
                                .BallisticCoefficientPsi(0.5)
                                .InitialVelocityFps(2800)
                                .ZeroAngleMOA(5.0)
                                .Build();
  puut->SplineCoefficients(kSrc.drags.data());
  puut->Reset();
  const lob::Context kAfterReset = puut->BallisticCoefficientPsi(0.5)
                                       .InitialVelocityFps(2800)
                                       .ZeroAngleMOA(5.0)
                                       .Build();
  EXPECT_EQ(kAfterReset.error, lob::ErrorT::kNone);
  const lob::Context kRef = lob::Builder()
                                .BallisticCoefficientPsi(0.5)
                                .InitialVelocityFps(2800)
                                .ZeroAngleMOA(5.0)
                                .Build();
  EXPECT_EQ(kAfterReset.drags, kRef.drags);
}

TEST_F(BuilderTestFixture, CustomTableBoatrightUsesDirectCd) {
  // Regression for kCD0 direct vs mass/diameter conversion
  // Build standard G1 with full Boatright geometry
  const lob::Context kStandard =
      puut->BallisticCoefficientPsi(0.5)
          .BCAtmosphere(lob::AtmosphereReferenceT::kIcao)
          .BCDragFunction(lob::DragFunctionT::kG1)
          .DiameterInch(0.308)
          .LengthInch(1.2)
          .MassGrains(175.0)
          .TwistInchesPerTurn(10.0)
          .InitialVelocityFps(2800)
          .ZeroAngleMOA(5.0)
          .WindSpeedMph(10.0)
          .WindHeading(lob::ClockAngleT::kIX)
          .Build();
  ASSERT_EQ(kStandard.error, lob::ErrorT::kNone);
  ASSERT_FALSE(std::isnan(kStandard.aerodynamic_jump));

  // Build custom table with same G1 data and same geometry — should use kCdRef
  // directly
  std::array<float, lob::dragtable::kTableSize> machs{};
  std::array<float, lob::dragtable::kTableSize> drags{};
  for (size_t i = 0; i < lob::dragtable::kTableSize; ++i) {
    machs.at(i) = lob::dragtable::kMachs.at(i);
    drags.at(i) = lob::dragtable::kG1Drags.at(i);
  }
  puut->Reset();
  const lob::Context kCustom = puut->DiameterInch(0.308)
                                   .LengthInch(1.2)
                                   .MassGrains(175.0)
                                   .TwistInchesPerTurn(10.0)
                                   .InitialVelocityFps(2800)
                                   .ZeroAngleMOA(5.0)
                                   .WindSpeedMph(10.0)
                                   .WindHeading(lob::ClockAngleT::kIX)
                                   .MachVsDragTable(machs, drags)
                                   .Build();
  ASSERT_EQ(kCustom.error, lob::ErrorT::kNone);
  ASSERT_FALSE(std::isnan(kCustom.aerodynamic_jump));
  // Custom table's Cd is direct, so its jump should be close to standard's
  // (within 10% — the mass/diameter conversion would make it ~30% different)
  EXPECT_NEAR(kCustom.aerodynamic_jump, kStandard.aerodynamic_jump, 0.5);
}

TEST_F(BuilderTestFixture, OpticLateralOffsetDefaultAndSetter) {
  SetupTestBuilder(*puut);
  const lob::Context kCtxDefault = puut->Build();
  EXPECT_DOUBLE_EQ(kCtxDefault.optic_offset, 0.0);

  // Positive offset: 1.5 inches to shooter's right -> -1.5 / 12 feet in frame Z
  constexpr double kOffsetInches = 1.5;
  constexpr double kInchesPerFoot = 12.0;
  constexpr double kExpectedOffsetFt = -kOffsetInches / kInchesPerFoot;
  constexpr double kTol = 1e-9;
  puut->OpticLateralOffsetInches(kOffsetInches);
  const lob::Context kCtxOffset = puut->Build();
  EXPECT_NEAR(kCtxOffset.optic_offset, kExpectedOffsetFt, kTol);

  // NaN input defaults to 0.0
  puut->OpticLateralOffsetInches(std::numeric_limits<double>::quiet_NaN());
  const lob::Context kCtxNan = puut->Build();
  EXPECT_DOUBLE_EQ(kCtxNan.optic_offset, 0.0);
}

TEST_F(BuilderTestFixture, ZeroAzimuthDirectSetterAndOOR) {
  SetupTestBuilder(*puut);
  const lob::Context kCtxDefault = puut->Build();
  EXPECT_DOUBLE_EQ(kCtxDefault.zero_azimuth, 0.0);

  // Valid zero azimuth (MOA)
  constexpr double kAzimuthMoa = -3.25;
  puut->ZeroAzimuthMOA(kAzimuthMoa);
  const lob::Context kCtxAzimuth = puut->Build();
  EXPECT_EQ(kCtxAzimuth.error, lob::ErrorT::kNone);
  EXPECT_DOUBLE_EQ(kCtxAzimuth.zero_azimuth, kAzimuthMoa);

  // Out of range (beyond 45 degrees in MOA)
  constexpr double kDegToMoa = 60.0;
  constexpr double kOorMoa = 46.0 * kDegToMoa;
  puut->ZeroAzimuthMOA(kOorMoa);
  const lob::Context kCtxOor = puut->Build();
  EXPECT_EQ(kCtxOor.error, lob::ErrorT::kZeroAngleOOR);

  // Negative out of range
  puut->ZeroAzimuthMOA(-kOorMoa);
  const lob::Context kCtxNegOor = puut->Build();
  EXPECT_EQ(kCtxNegOor.error, lob::ErrorT::kZeroAngleOOR);
}

TEST_F(BuilderTestFixture, BuildDoesNotMutateBuilderAcrossSubsequentBuilds) {
  // Probe 1: Army BC bands followed by custom table must not mutate
  // atmosphere_reference or ballistic_coefficient_psi for later bands builds.
  constexpr uint16_t kVelocity = 2800U;
  constexpr double kZeroDist = 100.0;
  const std::array<float, 2> kFps = {1500.0F, 3000.0F};
  const std::array<float, 2> kBcs = {0.450F, 0.420F};
  const std::array<float, 2> kCustomXs = {0.0F, 5.0F};
  const std::array<float, 2> kCustomYs = {0.2F, 0.3F};

  puut->InitialVelocityFps(kVelocity)
      .ZeroDistanceYds(kZeroDist)
      .BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
      .BCVelocityBands(kFps, kBcs);
  const lob::Context kCtx1 = puut->Build();
  ASSERT_EQ(kCtx1.error, lob::ErrorT::kNone);
  const float kInitialDrag0 = kCtx1.drags[0];

  // Configure custom table on same builder without Reset
  puut->MachVsDragTable(kCustomXs.data(), kCustomYs.data(), kCustomXs.size());
  const lob::Context kCtxTable = puut->Build();
  ASSERT_EQ(kCtxTable.error, lob::ErrorT::kNone);

  // Switch back to Army BC bands on same builder without Reset
  puut->BCAtmosphere(lob::AtmosphereReferenceT::kArmyStandardMetro)
      .BCVelocityBands(kFps, kBcs);
  const lob::Context kCtx2 = puut->Build();
  ASSERT_EQ(kCtx2.error, lob::ErrorT::kNone);
  EXPECT_FLOAT_EQ(kCtx2.drags[0], kInitialDrag0);
}

TEST_F(BuilderTestFixture, NonSpinningProjectileDoesNotReceiveAerodynamicJump) {
  // Probe 3: Projectile without twist or mass must have NaN stability
  // and zero aerodynamic jump, not Sg=0 evaluation.
  constexpr uint16_t kVelocity = 2750U;
  constexpr double kZeroDist = 100.0;
  constexpr double kBc = 0.372;
  constexpr double kDiameter = 0.224;
  constexpr double kLength = 1.0;
  constexpr double kWindSpeedMph = 10.0;
  constexpr double kWindHeadingDeg = 90.0;

  puut->InitialVelocityFps(kVelocity)
      .ZeroDistanceYds(kZeroDist)
      .BallisticCoefficientPsi(kBc)
      .DiameterInch(kDiameter)
      .LengthInch(kLength)
      .WindSpeedMph(kWindSpeedMph)
      .WindHeadingDeg(kWindHeadingDeg);

  // Case A: No twist and no mass
  const lob::Context kCtxNoTwist = puut->Build();
  ASSERT_EQ(kCtxNoTwist.error, lob::ErrorT::kNone);
  EXPECT_TRUE(std::isnan(kCtxNoTwist.stability_factor));
  EXPECT_DOUBLE_EQ(kCtxNoTwist.aerodynamic_jump, 0.0);

  // Case B: Twist explicitly 0
  puut->TwistInchesPerTurn(0.0);
  const lob::Context kCtxZeroTwist = puut->Build();
  ASSERT_EQ(kCtxZeroTwist.error, lob::ErrorT::kNone);
  EXPECT_TRUE(std::isnan(kCtxZeroTwist.stability_factor));
  EXPECT_DOUBLE_EQ(kCtxZeroTwist.aerodynamic_jump, 0.0);
}

TEST_F(BuilderTestFixture, MinimumEnergyVelocityClampsWithoutUint16Overflow) {
  // Probe 4: 1 grain + 65,535 ft-lbs minimum energy yields > 170,000 fps.
  // Must clamp to UINT16_MAX (65535) without integer wrap (40,740).
  constexpr uint16_t kVelocity = 3000U;
  constexpr double kBc = 0.400;
  constexpr double kMass1 = 1.0;
  constexpr double kMass2 = 2.0;
  constexpr uint16_t kMaxEnergy = 65535U;

  puut->InitialVelocityFps(kVelocity)
      .ZeroAngleMOA(0.0)
      .BallisticCoefficientPsi(kBc)
      .MassGrains(kMass1)
      .MinimumEnergy(kMaxEnergy);
  const lob::Context kCtx1 = puut->Build();
  ASSERT_EQ(kCtx1.error, lob::ErrorT::kNone);
  EXPECT_EQ(kCtx1.minimum_speed, kMaxEnergy);

  // 2 grains + 65,535 ft-lbs minimum energy
  puut->MassGrains(kMass2);
  const lob::Context kCtx2 = puut->Build();
  ASSERT_EQ(kCtx2.error, lob::ErrorT::kNone);
  EXPECT_EQ(kCtx2.minimum_speed, kMaxEnergy);
}

TEST_F(BuilderTestFixture, WindSpeedWithoutHeadingDefaultsToTailwind) {
  // Probe 5: Setting wind speed without heading must default to 12 o'clock
  // tailwind (x = speed, z = 0), not 3 o'clock crosswind (z = speed, x = 0).
  constexpr uint16_t kVelocity = 2800U;
  constexpr double kZeroDist = 100.0;
  constexpr double kBc = 0.400;
  constexpr double kWindSpeedMph = 10.0;
  constexpr double kFeetPerMile = 5280.0;
  constexpr double kSecondsPerHour = 3600.0;
  constexpr double kExpectedXFps =
      kWindSpeedMph * kFeetPerMile / kSecondsPerHour;

  puut->InitialVelocityFps(kVelocity)
      .ZeroDistanceYds(kZeroDist)
      .BallisticCoefficientPsi(kBc)
      .WindSpeedMph(kWindSpeedMph);
  const lob::Context kCtx = puut->Build();
  ASSERT_EQ(kCtx.error, lob::ErrorT::kNone);
  EXPECT_NEAR(kCtx.wind_nodes[0].x_fps, kExpectedXFps, 1e-4);
  EXPECT_NEAR(kCtx.wind_nodes[0].z_fps, 0.0, 1e-12);
}

TEST_F(BuilderTestFixture,
       BarometerAltitudeCorrectsPressureWithoutFiringSiteAltitude) {
  // Probe 6: Barometer altitude at 5,280 ft with pressure 30 inHg must
  // adjust pressure relative to default sea level firing site.
  // Barometer altitude at 70,000 ft alone must trigger kAltitudeOfBarometerOOR.
  constexpr uint16_t kVelocity = 2800U;
  constexpr double kZeroDist = 100.0;
  constexpr double kBc = 0.400;
  constexpr double kPressure = 30.0;
  constexpr double kBaroAlt = 5280.0;
  constexpr double kBaroAltOor = 70000.0;

  puut->InitialVelocityFps(kVelocity)
      .ZeroDistanceYds(kZeroDist)
      .BallisticCoefficientPsi(kBc)
      .AirPressureInHg(kPressure);

  const lob::Context kCtxSeaLevelBaro = puut->Build();
  ASSERT_EQ(kCtxSeaLevelBaro.error, lob::ErrorT::kNone);

  puut->AltitudeOfBarometerFt(kBaroAlt);
  const lob::Context kCtxElevatedBaro = puut->Build();
  ASSERT_EQ(kCtxElevatedBaro.error, lob::ErrorT::kNone);
  EXPECT_NE(kCtxElevatedBaro.drag_coeff, kCtxSeaLevelBaro.drag_coeff);

  puut->AltitudeOfBarometerFt(kBaroAltOor);
  const lob::Context kCtxOorBaro = puut->Build();
  EXPECT_EQ(kCtxOorBaro.error, lob::ErrorT::kAltitudeOfBarometerOOR);
}

TEST_F(BuilderTestFixture,
       NonFiniteAndExtremeScalarInputsProduceCorrectOorErrors) {
  // Probe 7: Non-finite inputs must not slip through to solver or cause
  // underflow.
  constexpr uint16_t kVelocity = 2800U;
  constexpr double kZeroDist = 100.0;
  constexpr double kBc = 0.400;
  constexpr double kExtremeBc = 1e308;
  constexpr double kExtremeColdTemp = -100.0;
  constexpr double kSosColdThreshold = 950.0;

  puut->InitialVelocityFps(kVelocity)
      .ZeroDistanceYds(kZeroDist)
      .BallisticCoefficientPsi(kBc);

  // Pressure inf -> kAirPressureOOR
  puut->AirPressureInHg(std::numeric_limits<double>::infinity());
  EXPECT_EQ(puut->Build().error, lob::ErrorT::kAirPressureOOR);
  puut->AirPressureInHg(lob::isa::kSeaLevelPressureInHg);

  // BC inf and BC 1e308 -> kBallisticCoefficientOOR
  puut->BallisticCoefficientPsi(std::numeric_limits<double>::infinity());
  EXPECT_EQ(puut->Build().error, lob::ErrorT::kBallisticCoefficientOOR);
  puut->BallisticCoefficientPsi(kExtremeBc);
  EXPECT_EQ(puut->Build().error, lob::ErrorT::kBallisticCoefficientOOR);
  puut->BallisticCoefficientPsi(kBc);

  // Wind speed inf -> kWindProfileInvalid
  puut->WindSpeedMph(std::numeric_limits<double>::infinity());
  EXPECT_EQ(puut->Build().error, lob::ErrorT::kWindProfileInvalid);
  puut->WindSpeedMph(0.0);

  // Temperature inf -> kAltitudeOfThermometerOOR
  puut->TemperatureDegF(std::numeric_limits<double>::infinity());
  EXPECT_EQ(puut->Build().error, lob::ErrorT::kAltitudeOfThermometerOOR);

  // Exact absolute zero (-459.67°F) -> kAltitudeOfThermometerOOR
  constexpr double kAbsoluteZeroDegF = -459.67;
  puut->TemperatureDegF(kAbsoluteZeroDegF);
  EXPECT_EQ(puut->Build().error, lob::ErrorT::kAltitudeOfThermometerOOR);

  // Cold temperature below -69.7°F (-100°F) should not be clamped
  puut->TemperatureDegF(kExtremeColdTemp);
  const lob::Context kCtxCold = puut->Build();
  ASSERT_EQ(kCtxCold.error, lob::ErrorT::kNone);
  EXPECT_LT(kCtxCold.speed_of_sound, kSosColdThreshold);
}

TEST_F(BuilderTestFixture, CoriolisAzimuthAndLatitudeValidatedIndependently) {
  constexpr uint16_t kVelocity = 2800U;
  constexpr double kZeroDist = 100.0;
  constexpr double kBc = 0.400;
  constexpr double kOorAzimuth = 999.0;
  constexpr double kOorLatitude = 200.0;

  puut->InitialVelocityFps(kVelocity)
      .ZeroDistanceYds(kZeroDist)
      .BallisticCoefficientPsi(kBc);

  // Azimuth alone out of range trips kAzimuthOOR
  puut->AzimuthDeg(kOorAzimuth);
  EXPECT_EQ(puut->Build().error, lob::ErrorT::kAzimuthOOR);

  // Latitude alone out of range trips kLatitudeOOR
  puut->AzimuthDeg(std::numeric_limits<double>::quiet_NaN());
  puut->LatitudeDeg(kOorLatitude);
  EXPECT_EQ(puut->Build().error, lob::ErrorT::kLatitudeOOR);
}

TEST(LobBuilderTest, RangeAngleNonFiniteReturnsError) {
  constexpr double kZeroDistanceYds = 100.0;
  constexpr double kBc = 0.5;
  constexpr uint16_t kVelocityFps = 2800U;
  const auto kResult =
      lob::Builder()
          .ZeroDistanceYds(kZeroDistanceYds)
          .BallisticCoefficientPsi(kBc)
          .InitialVelocityFps(kVelocityFps)
          .RangeAngleDeg(std::numeric_limits<double>::infinity())
          .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kRangeAngleOOR);
}

TEST(LobBuilderTest, NativeSplineNegativeCdAtLastKnotReturnsError) {
  constexpr float kBaseCd = 0.1F;
  constexpr float kNegativeLinearSlope = -100.0F;
  constexpr uint16_t kVelocityFps = 2800U;
  constexpr double kZeroAngleMoa = 5.0;
  std::array<float, lob::spline::kCoefsSize> coefs{};
  coefs.fill(kBaseCd);
  // Cause PolyVal on the last segment to evaluate to a negative Cd
  coefs.at((4 * (lob::spline::kSegmentCount - 1)) + 1) = kNegativeLinearSlope;
  const auto kResult = lob::Builder()
                           .InitialVelocityFps(kVelocityFps)
                           .ZeroAngleMOA(kZeroAngleMoa)
                           .SplineCoefficients(coefs.data())
                           .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kSplineCoefsInvalid);
}

TEST(LobBuilderTest,
     ExplicitZeroAngleWithZeroDistanceComputesGeometricAzimuth) {
  constexpr uint16_t kVelocityFps = 2800U;
  constexpr double kBc = 0.5;
  constexpr double kZeroAngleMoa = 5.0;
  constexpr double kZeroDistanceYds = 100.0;
  constexpr double kZeroDistanceFt = kZeroDistanceYds * 3.0;
  constexpr double kOpticLateralOffsetInches = 1.5;
  constexpr double kOpticLateralOffsetFt = -kOpticLateralOffsetInches / 12.0;
  constexpr double kTol = 1e-6;
  const auto kResult = lob::Builder()
                           .InitialVelocityFps(kVelocityFps)
                           .BallisticCoefficientPsi(kBc)
                           .ZeroAngleMOA(kZeroAngleMoa)
                           .ZeroDistanceYds(kZeroDistanceYds)
                           .OpticLateralOffsetInches(kOpticLateralOffsetInches)
                           .Build();
  ASSERT_EQ(kResult.error, lob::ErrorT::kNone);
  const double kExpectedRad =
      std::atan(kOpticLateralOffsetFt / kZeroDistanceFt);
  EXPECT_NEAR(kResult.zero_azimuth,
              lob::MoaT(lob::RadiansT(kExpectedRad)).Value(), kTol);
}

TEST(LobBuilderTest, ZeroAzimuthUnreachableReturnsError) {
  constexpr double kBc = 0.436;
  constexpr uint16_t kVelocityFps = 3100U;
  constexpr double kZeroDistanceYds = 100.0;
  constexpr double kWindSpeedMph = 10000.0;
  constexpr double kWindHeadingDeg = 90.0;
  const auto kResult = lob::Builder()
                           .BallisticCoefficientPsi(kBc)
                           .InitialVelocityFps(kVelocityFps)
                           .ZeroDistanceYds(kZeroDistanceYds)
                           .WindSpeedMph(kWindSpeedMph)
                           .WindHeadingDeg(kWindHeadingDeg)
                           .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kZeroUnreachable);
}

TEST(LobBuilderTest, GeometricZeroAzimuthOutOfRangeExplicitAngleReturnsError) {
  constexpr double kBc = 0.436;
  constexpr uint16_t kVelocityFps = 3100U;
  constexpr double kZeroAngleMoa = 5.0;
  constexpr double kZeroDistanceYds = 0.1;
  constexpr double kOpticOffsetInches = 12.0;
  const auto kResult = lob::Builder()
                           .BallisticCoefficientPsi(kBc)
                           .InitialVelocityFps(kVelocityFps)
                           .ZeroAngleMOA(kZeroAngleMoa)
                           .ZeroDistanceYds(kZeroDistanceYds)
                           .OpticLateralOffsetInches(kOpticOffsetInches)
                           .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kZeroAngleOOR);
}

TEST(LobBuilderTest, GeometricZeroAzimuthOutOfRangeFastPathReturnsError) {
  constexpr double kBc = 0.436;
  constexpr uint16_t kVelocityFps = 3100U;
  constexpr double kZeroDistanceYds = 0.1;
  constexpr double kOpticOffsetInches = 12.0;
  const auto kResult = lob::Builder()
                           .BallisticCoefficientPsi(kBc)
                           .InitialVelocityFps(kVelocityFps)
                           .ZeroDistanceYds(kZeroDistanceYds)
                           .OpticLateralOffsetInches(kOpticOffsetInches)
                           .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kZeroAngleOOR);
}

TEST(LobBuilderTest, CoupledZeroingSatisfiesZeroResidualsAtZeroDistance) {
  constexpr double kBc = 0.436;
  constexpr uint16_t kVelocityFps = 3000U;
  constexpr double kZeroDistanceYds = 100.0;
  constexpr double kWindSpeedMph = 10.0;
  constexpr double kWindHeadingDeg = 90.0;
  constexpr double kOpticOffsetInches = 1.0;
  constexpr double kOpticHeightInches = 1.5;
  const auto kCtx = lob::Builder()
                        .BallisticCoefficientPsi(kBc)
                        .InitialVelocityFps(kVelocityFps)
                        .ZeroDistanceYds(kZeroDistanceYds)
                        .OpticHeightInches(kOpticHeightInches)
                        .OpticLateralOffsetInches(kOpticOffsetInches)
                        .WindSpeedMph(kWindSpeedMph)
                        .WindHeadingDeg(kWindHeadingDeg)
                        .Build();
  ASSERT_EQ(kCtx.error, lob::ErrorT::kNone);
  lob::Output out{};
  constexpr uint32_t kZeroDistanceFt = 300U;
  ASSERT_EQ(lob::Solve(kCtx, kZeroDistanceFt, &out), 1U);
  constexpr double kResidualTolInches = 0.05;
  EXPECT_NEAR(out.elevation, 0.0, kResidualTolInches);
  EXPECT_NEAR(out.deflection, 0.0, kResidualTolInches);
}

TEST(LobBuilderTest, CoupledZeroingRefinedSolveAngleNaNReturnsUnreachable) {
  constexpr double kBc = 0.2;
  constexpr double kDiameter = 0.308;
  constexpr double kMassGrains = 168.0;
  constexpr uint16_t kVelocityFps = 400U;
  constexpr double kZeroDistanceYds = 842.0;
  constexpr double kWindSpeedMph = 100.0;
  constexpr double kWindHeadingDeg = 90.0;
  const auto kCtx = lob::Builder()
                        .BallisticCoefficientPsi(kBc)
                        .DiameterInch(kDiameter)
                        .MassGrains(kMassGrains)
                        .InitialVelocityFps(kVelocityFps)
                        .ZeroDistanceYds(kZeroDistanceYds)
                        .WindSpeedMph(kWindSpeedMph)
                        .WindHeadingDeg(kWindHeadingDeg)
                        .Build();
  EXPECT_EQ(kCtx.error, lob::ErrorT::kZeroUnreachable);
}

TEST(LobBuilderTest, CoriolisEquatorialDueNorthAndSouthTriggerCoupledZeroing) {
  constexpr double kBc = 0.33;
  constexpr uint16_t kVelocityFps = 2800U;
  constexpr double kZeroDistanceYds = 500.0;
  constexpr uint32_t kZeroDistanceFt = 1500U;
  constexpr double kEquatorLatDeg = 0.0;
  constexpr double kNorthAzimuthDeg = 0.0;
  constexpr double kSouthAzimuthDeg = 180.0;
  constexpr double kZeroResidualTolIn = 0.05;
  constexpr double kCoriolisSinPiTol = 1e-18;

  const lob::Context kNorth = lob::Builder()
                                  .BallisticCoefficientPsi(kBc)
                                  .BCDragFunction(lob::DragFunctionT::kG7)
                                  .InitialVelocityFps(kVelocityFps)
                                  .ZeroDistanceYds(kZeroDistanceYds)
                                  .LatitudeDeg(kEquatorLatDeg)
                                  .AzimuthDeg(kNorthAzimuthDeg)
                                  .Build();
  ASSERT_EQ(kNorth.error, lob::ErrorT::kNone);
  EXPECT_DOUBLE_EQ(kNorth.coriolis.sin_l, 0.0);
  EXPECT_DOUBLE_EQ(kNorth.coriolis.cos_l_sin_a, 0.0);
  EXPECT_GT(kNorth.coriolis.cos_l_cos_a, 0.0);

  const lob::Context kSouth = lob::Builder()
                                  .BallisticCoefficientPsi(kBc)
                                  .BCDragFunction(lob::DragFunctionT::kG7)
                                  .InitialVelocityFps(kVelocityFps)
                                  .ZeroDistanceYds(kZeroDistanceYds)
                                  .LatitudeDeg(kEquatorLatDeg)
                                  .AzimuthDeg(kSouthAzimuthDeg)
                                  .Build();
  ASSERT_EQ(kSouth.error, lob::ErrorT::kNone);
  EXPECT_DOUBLE_EQ(kSouth.coriolis.sin_l, 0.0);
  EXPECT_NEAR(kSouth.coriolis.cos_l_sin_a, 0.0, kCoriolisSinPiTol);
  EXPECT_LT(kSouth.coriolis.cos_l_cos_a, 0.0);

  lob::Output north_out{};
  lob::Output south_out{};
  ASSERT_EQ(lob::Solve(kNorth, kZeroDistanceFt, &north_out), 1U);
  ASSERT_EQ(lob::Solve(kSouth, kZeroDistanceFt, &south_out), 1U);
  EXPECT_NEAR(north_out.elevation, 0.0, kZeroResidualTolIn);
  EXPECT_NEAR(north_out.deflection, 0.0, kZeroResidualTolIn);
  EXPECT_NEAR(south_out.elevation, 0.0, kZeroResidualTolIn);
  EXPECT_NEAR(south_out.deflection, 0.0, kZeroResidualTolIn);
}

TEST(LobBuilderTest, RangeAngleOutOfRangeAndNonFiniteRejected) {
  constexpr double kBc = 0.5;
  constexpr uint16_t kVelocityFps = 2800U;
  constexpr double kZeroAngleMoa = 5.0;
  constexpr double kMinInvalidDeg = -90.0;
  constexpr double kBelowMinInvalidDeg = -95.0;
  constexpr double kMaxInvalidDeg = 90.0;
  constexpr double kAboveMaxInvalidDeg = 95.0;
  const double kInfinity = std::numeric_limits<double>::infinity();

  const std::array<double, 6> kInvalidAngles = {
      kMinInvalidDeg,      kBelowMinInvalidDeg, kMaxInvalidDeg,
      kAboveMaxInvalidDeg, -kInfinity,          kInfinity};
  for (const double kAngle : kInvalidAngles) {
    EXPECT_EQ(lob::Builder()
                  .BallisticCoefficientPsi(kBc)
                  .InitialVelocityFps(kVelocityFps)
                  .ZeroAngleMOA(kZeroAngleMoa)
                  .RangeAngleDeg(kAngle)
                  .Build()
                  .error,
              lob::ErrorT::kRangeAngleOOR);
  }
}

TEST(LobBuilderTest, RangeAngleValidBoundariesAndNaNDefault) {
  constexpr double kBc = 0.5;
  constexpr uint16_t kVelocityFps = 2800U;
  constexpr double kZeroAngleMoa = 5.0;
  constexpr double kMinValidDeg = -89.0;
  constexpr double kMaxValidDeg = 89.0;
  const double kNaN = std::numeric_limits<double>::quiet_NaN();

  const lob::Context kNanCtx = lob::Builder()
                                   .BallisticCoefficientPsi(kBc)
                                   .InitialVelocityFps(kVelocityFps)
                                   .ZeroAngleMOA(kZeroAngleMoa)
                                   .RangeAngleDeg(kNaN)
                                   .Build();
  ASSERT_EQ(kNanCtx.error, lob::ErrorT::kNone);
  EXPECT_DOUBLE_EQ(kNanCtx.gravity.x, 0.0);
  EXPECT_DOUBLE_EQ(kNanCtx.gravity.y, -lob::kStandardGravityFtPerSecSq);

  const std::array<double, 2> kValidAngles = {kMinValidDeg, kMaxValidDeg};
  for (const double kAngle : kValidAngles) {
    EXPECT_EQ(lob::Builder()
                  .BallisticCoefficientPsi(kBc)
                  .InitialVelocityFps(kVelocityFps)
                  .ZeroAngleMOA(kZeroAngleMoa)
                  .RangeAngleDeg(kAngle)
                  .Build()
                  .error,
              lob::ErrorT::kNone);
  }
}

TEST(LobBuilderTest, CustomTableSplineNonFiniteKnotAndLastCdReturnError) {
  constexpr uint16_t kVelocityFps = 2800U;
  constexpr double kZeroAngleMoa = 5.0;
  constexpr float kBaseDrag = 0.5F;
  constexpr float kHugeDrag = 1e35F;

  // Steep slope inside (0, 5) overflows Hermite extrapolation at knot 0 -> NaN
  const std::array<float, 2> kSteepLowMachs = {1.0F, 1.0001F};
  const std::array<float, 2> kSteepLowDrags = {kBaseDrag, kHugeDrag};
  const lob::Context kBadKnot =
      lob::Builder()
          .InitialVelocityFps(kVelocityFps)
          .ZeroAngleMOA(kZeroAngleMoa)
          .MachVsDragTable(kSteepLowMachs, kSteepLowDrags)
          .Build();
  EXPECT_EQ(kBadKnot.error, lob::ErrorT::kMachDragTableInvalid);

  // Steep slope after knot 14 (3.927) leaves all segment starts at 0.5F
  // while PolyVal at Mach 5.0 overflows to non-finite kLastCd
  const std::array<float, 4> kSteepTailMachs = {0.0F, 3.95F, 4.0F, 4.0001F};
  const std::array<float, 4> kSteepTailDrags = {kBaseDrag, kBaseDrag, kBaseDrag,
                                                kHugeDrag};
  const lob::Context kBadLast =
      lob::Builder()
          .InitialVelocityFps(kVelocityFps)
          .ZeroAngleMOA(kZeroAngleMoa)
          .MachVsDragTable(kSteepTailMachs, kSteepTailDrags)
          .Build();
  EXPECT_EQ(kBadLast.error, lob::ErrorT::kMachDragTableInvalid);
}

TEST(LobBuilderTest, NativeSplineOverflowingLastCdReturnsError) {
  constexpr uint16_t kVelocityFps = 2800U;
  constexpr double kZeroAngleMoa = 5.0;
  constexpr float kBaseCd = 0.5F;
  constexpr size_t kLastSegCubicIdx =
      (4U * (lob::spline::kSegmentCount - 1U)) + 3U;

  std::array<float, lob::kLobCoeffsSize> coefs{};
  coefs.fill(kBaseCd);
  // All coefficients are finite, but t = 5.0 - kKnots[14] > 1.0 overflows
  // PolyVal on the last segment to +Inf
  coefs.at(kLastSegCubicIdx) = std::numeric_limits<float>::max();
  const lob::Context kResult = lob::Builder()
                                   .InitialVelocityFps(kVelocityFps)
                                   .ZeroAngleMOA(kZeroAngleMoa)
                                   .SplineCoefficients(coefs)
                                   .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kSplineCoefsInvalid);
}

TEST(LobBuilderTest, UniformWindHeadingBoundsAndNaNDefault) {
  constexpr double kBc = 0.5;
  constexpr uint16_t kVelocityFps = 2800U;
  constexpr double kZeroAngleMoa = 5.0;
  constexpr double kWindSpeedMph = 10.0;
  constexpr double kMaxValidNegHeadingDeg = -270.0;
  constexpr double kJustPastPosLimitDeg = -271.0;
  constexpr double kLargeNegHeadingDeg = -360.0;
  constexpr double kLargePosHeadingDeg = 1080.0;
  constexpr double kTol = 1e-12;
  const double kInfinity = std::numeric_limits<double>::infinity();
  const double kNaN = std::numeric_limits<double>::quiet_NaN();

  auto build_with_heading = [&](double heading_deg) {
    return lob::Builder()
        .BallisticCoefficientPsi(kBc)
        .InitialVelocityFps(kVelocityFps)
        .ZeroAngleMOA(kZeroAngleMoa)
        .WindHeadingDeg(heading_deg)
        .WindSpeedMph(kWindSpeedMph)
        .Build();
  };

  const std::array<double, 5> kInvalidHeadings = {
      kInfinity, -kInfinity, kJustPastPosLimitDeg, kLargeNegHeadingDeg,
      kLargePosHeadingDeg};
  for (const double kHeading : kInvalidHeadings) {
    EXPECT_EQ(build_with_heading(kHeading).error, lob::ErrorT::kWindHeadingOOR);
  }

  EXPECT_EQ(build_with_heading(kMaxValidNegHeadingDeg).error,
            lob::ErrorT::kNone);

  const lob::Context kNanHeading = build_with_heading(kNaN);
  ASSERT_EQ(kNanHeading.error, lob::ErrorT::kNone);
  EXPECT_GT(kNanHeading.wind_nodes.at(0).x_fps, 0.0);
  EXPECT_NEAR(kNanHeading.wind_nodes.at(0).z_fps, 0.0, kTol);
}

TEST(LobBuilderTest, ProjectileNonFiniteAndZeroSpinValidation) {
  constexpr double kBc = 0.425;
  constexpr uint16_t kVelocityFps = 2700U;
  constexpr double kZeroAngleMoa = 5.0;
  constexpr double kDiameterIn = 0.308;
  constexpr double kLengthIn = 1.25;
  constexpr double kTwistInPerTurn = 10.0;
  constexpr double kTinyDimIn = 1e-10;
  constexpr double kHugeMassGrains = 1e300;
  const double kInfinity = std::numeric_limits<double>::infinity();

  EXPECT_EQ(lob::Builder()
                .BallisticCoefficientPsi(kBc)
                .InitialVelocityFps(kVelocityFps)
                .ZeroAngleMOA(kZeroAngleMoa)
                .DiameterInch(kInfinity)
                .Build()
                .error,
            lob::ErrorT::kDiameterOOR);

  EXPECT_EQ(lob::Builder()
                .BallisticCoefficientPsi(kBc)
                .InitialVelocityFps(kVelocityFps)
                .ZeroAngleMOA(kZeroAngleMoa)
                .LengthInch(kInfinity)
                .Build()
                .error,
            lob::ErrorT::kLengthOOR);

  EXPECT_EQ(lob::Builder()
                .BallisticCoefficientPsi(kBc)
                .InitialVelocityFps(kVelocityFps)
                .ZeroAngleMOA(kZeroAngleMoa)
                .MassGrains(kInfinity)
                .Build()
                .error,
            lob::ErrorT::kMassOOR);

  const lob::Context kZeroMassCtx = lob::Builder()
                                        .BallisticCoefficientPsi(kBc)
                                        .InitialVelocityFps(kVelocityFps)
                                        .ZeroAngleMOA(kZeroAngleMoa)
                                        .DiameterInch(kDiameterIn)
                                        .LengthInch(kLengthIn)
                                        .MassGrains(0.0)
                                        .TwistInchesPerTurn(kTwistInPerTurn)
                                        .Build();
  ASSERT_EQ(kZeroMassCtx.error, lob::ErrorT::kNone);
  EXPECT_TRUE(std::isnan(kZeroMassCtx.stability_factor));

  const lob::Context kOverflowSgCtx = lob::Builder()
                                          .BallisticCoefficientPsi(kBc)
                                          .InitialVelocityFps(kVelocityFps)
                                          .ZeroAngleMOA(kZeroAngleMoa)
                                          .DiameterInch(kTinyDimIn)
                                          .LengthInch(kTinyDimIn)
                                          .MassGrains(kHugeMassGrains)
                                          .TwistInchesPerTurn(kTinyDimIn)
                                          .Build();
  ASSERT_EQ(kOverflowSgCtx.error, lob::ErrorT::kNone);
  EXPECT_TRUE(std::isnan(kOverflowSgCtx.stability_factor));
}

TEST(LobBuilderTest, ZeroAngleAzimuthDistanceAndMaxTimeBounds) {
  constexpr double kBc = 0.436;
  constexpr uint16_t kVelocityFps = 3100U;
  constexpr double kZeroAngleMoa = 5.0;
  constexpr double kShortZeroDistYds = 0.1;
  constexpr double kNegOpticOffsetIn = -12.0;
  constexpr double kNegZeroAngleDeg = -46.0;
  constexpr double kMoaPerDeg = 60.0;
  constexpr double kNegZeroDistanceYds = -100.0;
  const double kInfinity = std::numeric_limits<double>::infinity();

  // Positive geometric zero azimuth (> +45 deg) via negative lateral offset
  EXPECT_EQ(lob::Builder()
                .BallisticCoefficientPsi(kBc)
                .InitialVelocityFps(kVelocityFps)
                .ZeroAngleMOA(kZeroAngleMoa)
                .ZeroDistanceYds(kShortZeroDistYds)
                .OpticLateralOffsetInches(kNegOpticOffsetIn)
                .Build()
                .error,
            lob::ErrorT::kZeroAngleOOR);

  // Non-finite zero azimuth
  EXPECT_EQ(lob::Builder()
                .BallisticCoefficientPsi(kBc)
                .InitialVelocityFps(kVelocityFps)
                .ZeroAngleMOA(kZeroAngleMoa)
                .ZeroAzimuthMOA(kInfinity)
                .Build()
                .error,
            lob::ErrorT::kZeroAngleOOR);

  // Explicit zero angle with non-positive zero distance zeroes azimuth
  const lob::Context kNegDistWithAngle =
      lob::Builder()
          .BallisticCoefficientPsi(kBc)
          .InitialVelocityFps(kVelocityFps)
          .ZeroAngleMOA(kZeroAngleMoa)
          .ZeroDistanceYds(kNegZeroDistanceYds)
          .Build();
  ASSERT_EQ(kNegDistWithAngle.error, lob::ErrorT::kNone);
  EXPECT_DOUBLE_EQ(kNegDistWithAngle.zero_azimuth, 0.0);

  // Non-finite and negative OOR zero angle
  EXPECT_EQ(lob::Builder()
                .BallisticCoefficientPsi(kBc)
                .InitialVelocityFps(kVelocityFps)
                .ZeroAngleMOA(kInfinity)
                .Build()
                .error,
            lob::ErrorT::kZeroAngleOOR);
  EXPECT_EQ(lob::Builder()
                .BallisticCoefficientPsi(kBc)
                .InitialVelocityFps(kVelocityFps)
                .ZeroAngleMOA(kNegZeroAngleDeg * kMoaPerDeg)
                .Build()
                .error,
            lob::ErrorT::kZeroAngleOOR);

  // Non-finite zero distance without explicit zero angle
  EXPECT_EQ(lob::Builder()
                .BallisticCoefficientPsi(kBc)
                .InitialVelocityFps(kVelocityFps)
                .ZeroDistanceYds(kInfinity)
                .Build()
                .error,
            lob::ErrorT::kZeroDistanceOOR);

  // Non-finite max time
  EXPECT_EQ(lob::Builder()
                .BallisticCoefficientPsi(kBc)
                .InitialVelocityFps(kVelocityFps)
                .ZeroAngleMOA(kZeroAngleMoa)
                .MaximumTime(kInfinity)
                .Build()
                .error,
            lob::ErrorT::kMaximumTimeOOR);
}

TEST(LobBuilderTest, CoupledZeroingExplicitAzimuthMaxIterAndAzimuthFirst) {
  // Explicit zero azimuth skips coupled refinement while solving elevation
  constexpr double kBcExplicit = 0.436;
  constexpr uint16_t kVelExplicitFps = 3000U;
  constexpr double kZeroDistExplicitYds = 100.0;
  constexpr double kExplicitAzimuthMoa = 1.5;
  constexpr double kCrosswindMph = 10.0;
  constexpr double kCrosswindHeadingDeg = 90.0;
  const lob::Context kExplicitAzCtx = lob::Builder()
                                          .BallisticCoefficientPsi(kBcExplicit)
                                          .InitialVelocityFps(kVelExplicitFps)
                                          .ZeroDistanceYds(kZeroDistExplicitYds)
                                          .ZeroAzimuthMOA(kExplicitAzimuthMoa)
                                          .WindSpeedMph(kCrosswindMph)
                                          .WindHeadingDeg(kCrosswindHeadingDeg)
                                          .Build();
  ASSERT_EQ(kExplicitAzCtx.error, lob::ErrorT::kNone);
  EXPECT_DOUBLE_EQ(kExplicitAzCtx.zero_azimuth, kExplicitAzimuthMoa);

  // Strong crosswind + steep drop hits coupled loop limit (4 iterations)
  constexpr double kBcCoupled = 0.15;
  constexpr uint16_t kVelCoupledFps = 600U;
  constexpr double kZeroDistCoupledYds = 900.0;
  constexpr uint32_t kZeroDistCoupledFt = 2700U;
  constexpr double kStrongCrosswindMph = 150.0;
  constexpr double kCoupledResidualTolIn = 0.2;
  const lob::Context kMaxIterCtx = lob::Builder()
                                       .BallisticCoefficientPsi(kBcCoupled)
                                       .InitialVelocityFps(kVelCoupledFps)
                                       .ZeroDistanceYds(kZeroDistCoupledYds)
                                       .WindSpeedMph(kStrongCrosswindMph)
                                       .WindHeadingDeg(kCrosswindHeadingDeg)
                                       .Build();
  ASSERT_EQ(kMaxIterCtx.error, lob::ErrorT::kNone);
  lob::Output max_iter_out{};
  ASSERT_EQ(lob::Solve(kMaxIterCtx, kZeroDistCoupledFt, &max_iter_out), 1U);
  EXPECT_NEAR(max_iter_out.elevation, 0.0, kCoupledResidualTolIn);
  EXPECT_NEAR(max_iter_out.deflection, 0.0, kCoupledResidualTolIn);

  // Azimuth converges within tolerance while elevation continues refining
  constexpr double kBcSteep = 0.30;
  constexpr uint16_t kVelSteepFps = 300U;
  constexpr double kZeroDistSteepYds = 500.0;
  constexpr uint32_t kZeroDistSteepFt = 1500U;
  constexpr double kLargeOpticOffsetIn = -17000.0;
  constexpr double kTinyCrosswindMph = 0.002;
  constexpr double kStrictResidualTolIn = 0.05;
  const lob::Context kAzFirstCtx =
      lob::Builder()
          .BallisticCoefficientPsi(kBcSteep)
          .InitialVelocityFps(kVelSteepFps)
          .ZeroDistanceYds(kZeroDistSteepYds)
          .OpticLateralOffsetInches(kLargeOpticOffsetIn)
          .WindSpeedMph(kTinyCrosswindMph)
          .WindHeadingDeg(kCrosswindHeadingDeg)
          .Build();
  ASSERT_EQ(kAzFirstCtx.error, lob::ErrorT::kNone);
  lob::Output az_first_out{};
  ASSERT_EQ(lob::Solve(kAzFirstCtx, kZeroDistSteepFt, &az_first_out), 1U);
  EXPECT_NEAR(az_first_out.elevation, 0.0, kStrictResidualTolIn);
  EXPECT_NEAR(az_first_out.deflection, 0.0, kStrictResidualTolIn);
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
