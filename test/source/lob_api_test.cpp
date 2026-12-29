// Copyright (c) 2025  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>

#include "eng_units.hpp"
#include "lob/lob.h"
#include "lob/lob.hpp"

namespace tests {

TEST(LobAPITest, Version) {
  const char* version_string = lob::Version();
  EXPECT_NE(version_string, nullptr);
  uint8_t dot_count = 0U;
  for (uint8_t i = 0U; version_string[i] != '\0'; i++) {
    if (version_string[i] == '.') {
      dot_count++;
    }
  }
  EXPECT_EQ(2, dot_count) << version_string;
}

#ifndef LOB_PROJECT_VERSION
#error "LOB_PROJECT_VERSION must be defined by CMake"
#endif

TEST(LobAPITest, VersionMatchesProjectVersion) {
  EXPECT_STREQ(lob::Version(), LOB_PROJECT_VERSION);
}

TEST(LobELRForwardTest, SolveELRRejectsInvalidArguments) {
  const uint32_t kRangeFt = 300U;
  LobOutput out{};
  const LobContext kBad{};
  EXPECT_EQ(LobSolveELR(nullptr, &kRangeFt, &out, 1U), 0U);
  EXPECT_EQ(LobSolveELR(&kBad, nullptr, &out, 1U), 0U);
  EXPECT_EQ(LobSolveELR(&kBad, &kRangeFt, nullptr, 1U), 0U);
  EXPECT_EQ(LobSolveELR(&kBad, &kRangeFt, &out, 0U), 0U);
}

namespace {

lob::Context BuildOrdinaryContext() {
  const double kTestBC = 0.436;
  const uint16_t kTestMuzzleVelocity = 3100U;
  const double kTestZeroAngle = 6.11;
  return lob::Builder()
      .BallisticCoefficientPsi(kTestBC)
      .InitialVelocityFps(kTestMuzzleVelocity)
      .ZeroAngleMOA(kTestZeroAngle)
      .Build();
}

}  // namespace

TEST(LobELRForwardTest, OrdinaryTrajectoryCountVelocityMatchesFastSolve) {
  const lob::Context kCtx = BuildOrdinaryContext();
  ASSERT_EQ(kCtx.error, lob::ErrorT::kNone);
  const std::array<uint32_t, 3> kRanges = {300U, 900U, 1800U};
  std::array<lob::Output, 3> fast{};
  std::array<lob::Output, 3> elr{};
  ASSERT_EQ(lob::Solve(kCtx, kRanges, &fast), kRanges.size());
  ASSERT_EQ(lob::SolveELR(kCtx, kRanges, &elr), kRanges.size());
  for (size_t i = 0; i < kRanges.size(); ++i) {
    EXPECT_EQ(fast.at(i).range, elr.at(i).range);
    EXPECT_NEAR(fast.at(i).velocity, elr.at(i).velocity, 1.0);
  }
}

TEST(LobELRForwardTest, OrdinaryTrajectoryAngleTimeMatchesFastSolve) {
  const lob::Context kCtx = BuildOrdinaryContext();
  ASSERT_EQ(kCtx.error, lob::ErrorT::kNone);
  const std::array<uint32_t, 3> kRanges = {300U, 900U, 1800U};
  std::array<lob::Output, 3> fast{};
  std::array<lob::Output, 3> elr{};
  ASSERT_EQ(lob::Solve(kCtx, kRanges, &fast), kRanges.size());
  ASSERT_EQ(lob::SolveELR(kCtx, kRanges, &elr), kRanges.size());
  for (size_t i = 0; i < kRanges.size(); ++i) {
    EXPECT_NEAR(lob::InchToMoa(fast.at(i).elevation, fast.at(i).range),
                lob::InchToMoa(elr.at(i).elevation, elr.at(i).range), 0.1);
    EXPECT_NEAR(fast.at(i).time_of_flight, elr.at(i).time_of_flight, 0.01);
  }
}

TEST(LobELRForwardTest, SolveELRWrappersLinkAndSolve) {
  const double kTestBC = 0.436;
  const uint16_t kTestMuzzleVelocity = 3100U;
  const double kTestZeroAngle = 6.11;
  const lob::Context kCtx = lob::Builder()
                                .BallisticCoefficientPsi(kTestBC)
                                .InitialVelocityFps(kTestMuzzleVelocity)
                                .ZeroAngleMOA(kTestZeroAngle)
                                .Build();
  ASSERT_EQ(kCtx.error, lob::ErrorT::kNone);
  const std::array<uint32_t, 2> kRanges = {300U, 900U};
  std::array<lob::Output, 2> array_outs{};
  lob::Output pointer_out{};
  lob::Output single_out{};
  EXPECT_EQ(lob::SolveELR(kCtx, kRanges.data(), &pointer_out, 1U), 1U);
  EXPECT_EQ(lob::SolveELR(kCtx, kRanges, &array_outs), kRanges.size());
  EXPECT_EQ(lob::SolveELR(kCtx, kRanges.at(0), &single_out), 1U);
}

TEST(LobAPITest, SolverSkipsPoorlyFormedInput) {
  const lob::Context kA{};
  const uint32_t kB = 100U;
  lob::Output out;
  const auto kSize = lob::Solve(kA, &kB, &out, 1U);
  EXPECT_EQ(kSize, 0);
}

TEST(LobAPITest, MaximumTimeOfFlight) {
  const double kTestBC = 0.436;
  const uint16_t kTestMuzzleVelocity = 3100U;
  const double kTestZeroAngle = 6.11;
  const double kMaxTime = 1.5;
  const lob::Context kResult = lob::Builder()
                                   .BallisticCoefficientPsi(kTestBC)
                                   .InitialVelocityFps(kTestMuzzleVelocity)
                                   .ZeroAngleMOA(kTestZeroAngle)
                                   .MaximumTime(kMaxTime)
                                   .Build();

  const uint32_t kRange = 5'000U;
  lob::Output out;
  const auto kSize = lob::Solve(kResult, &kRange, &out, 1U);
  EXPECT_EQ(kSize, 1);
  EXPECT_NEAR(out.time_of_flight, kMaxTime, 1E-3);
  EXPECT_GT(out.time_of_flight, 0.0);
  EXPECT_GT(out.velocity, 0);
}

TEST(LobAPITest, MinimumVelocity) {
  const double kTestBC = 0.436;
  const uint16_t kTestMuzzleVelocity = 3100U;
  const double kTestZeroAngle = 6.11;
  const uint16_t kMinimumVelocity = 2'000U;
  const lob::Context kResult = lob::Builder()
                                   .BallisticCoefficientPsi(kTestBC)
                                   .InitialVelocityFps(kTestMuzzleVelocity)
                                   .ZeroAngleMOA(kTestZeroAngle)
                                   .MinimumSpeed(kMinimumVelocity)
                                   .Build();
  const uint32_t kRange = 5'000U;
  lob::Output out;
  const auto kSize = lob::Solve(kResult, &kRange, &out, 1U);
  EXPECT_EQ(kSize, 1);
  constexpr double kVelTolFps = 1e-6;
  EXPECT_NEAR(out.velocity, static_cast<double>(kMinimumVelocity), kVelTolFps);
}

TEST(LobAPITest, MinimumEnergy) {
  const double kTestBC = 0.436;
  const uint16_t kTestMuzzleVelocity = 3100U;
  const double kGrains = 130.0;
  const double kTestZeroAngle = 6.11;
  const uint16_t kMinimumEnergy = 1'000U;
  const lob::Context kResult = lob::Builder()
                                   .BallisticCoefficientPsi(kTestBC)
                                   .InitialVelocityFps(kTestMuzzleVelocity)
                                   .MassGrains(kGrains)
                                   .ZeroAngleMOA(kTestZeroAngle)
                                   .MinimumEnergy(kMinimumEnergy)
                                   .Build();
  const uint32_t kRange = 5'000U;
  lob::Output out;
  const auto kSize = lob::Solve(kResult, &kRange, &out, 1U);
  EXPECT_EQ(kSize, 1);
  EXPECT_EQ(out.energy, kMinimumEnergy);
}

TEST(LobAPITest, RunUntilFallStop) {
  const double kTestBC = 0.436;
  const uint16_t kTestMuzzleVelocity = 3100U;
  const double kGrains = 130.0;
  const double kTestZeroAngle = 6.11;
  const lob::Context kResult = lob::Builder()
                                   .BallisticCoefficientPsi(kTestBC)
                                   .InitialVelocityFps(kTestMuzzleVelocity)
                                   .MassGrains(kGrains)
                                   .ZeroAngleMOA(kTestZeroAngle)
                                   .Build();
  const uint32_t kRange = 50'000U;
  lob::Output out;
  const auto kSize = lob::Solve(kResult, &kRange, &out, 1U);
  EXPECT_EQ(kSize, 1);
  EXPECT_LT(out.range, kRange);
}

TEST(LobAPITest, FreeFallTermination) {
  const double kTestBC = 0.436;
  const uint16_t kTestMuzzleVelocity = 3100U;
  const double kTestZeroAngle = 6.11;
  const lob::Context kResult = lob::Builder()
                                   .BallisticCoefficientPsi(kTestBC)
                                   .InitialVelocityFps(kTestMuzzleVelocity)
                                   .ZeroAngleMOA(kTestZeroAngle)
                                   .Build();
  const uint32_t kRange = 50'000U;
  lob::Output out;
  const auto kSize = lob::Solve(kResult, &kRange, &out, 1U);
  EXPECT_EQ(kSize, 1);
}

TEST(LobAPITest, NonMonotonicRangesRejected) {
  const double kTestBC = 0.436;
  const uint16_t kTestMuzzleVelocity = 3100U;
  const double kTestZeroAngle = 6.11;
  const lob::Context kResult = lob::Builder()
                                   .BallisticCoefficientPsi(kTestBC)
                                   .InitialVelocityFps(kTestMuzzleVelocity)
                                   .ZeroAngleMOA(kTestZeroAngle)
                                   .Build();
  const std::array<uint32_t, 2> kRanges = {100U, 50U};
  std::array<lob::Output, 2> out{};
  const auto kSize = lob::Solve(kResult, kRanges, &out);
  EXPECT_EQ(kSize, 0);
}

TEST(LobELRForwardTest, SolveELRRejectsNonMonotonicRanges) {
  const double kTestBC = 0.436;
  const uint16_t kTestMuzzleVelocity = 3100U;
  const double kTestZeroAngle = 6.11;
  const lob::Context kResult = lob::Builder()
                                   .BallisticCoefficientPsi(kTestBC)
                                   .InitialVelocityFps(kTestMuzzleVelocity)
                                   .ZeroAngleMOA(kTestZeroAngle)
                                   .Build();
  const std::array<uint32_t, 2> kRanges = {100U, 50U};
  std::array<lob::Output, 2> out{};
  EXPECT_EQ(lob::SolveELR(kResult, kRanges, &out), 0U);
}

TEST(LobAPITest, ZeroAngleSearchNegativeBracket) {
  const lob::Context kCtx = lob::Builder()
                                .BallisticCoefficientPsi(0.436)
                                .InitialVelocityFps(3100U)
                                .ZeroDistanceYds(100.0)
                                .ZeroImpactHeightInches(-60.0)
                                .OpticHeightInches(3.0)
                                .Build();
  EXPECT_EQ(kCtx.error, lob::ErrorT::kNone);
  EXPECT_FALSE(std::isnan(kCtx.zero_angle));
  EXPECT_LT(kCtx.zero_angle, 0.0);
  EXPECT_GT(kCtx.zero_angle, -45.0 * 60.0);
}

TEST(LobAPITest, ZeroAngleSearchExhaustsIterations) {
  const lob::Context kCtx = lob::Builder()
                                .BallisticCoefficientPsi(0.1)
                                .InitialVelocityFps(600U)
                                .ZeroDistanceYds(2000.0)
                                .Build();
  EXPECT_EQ(kCtx.error, lob::ErrorT::kZeroUnreachable);
  EXPECT_TRUE(std::isnan(kCtx.zero_angle));
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity)
TEST(LobAPITest, ZeroAngleSearchExtremeInputsDontCrash) {
  const std::array<double, 5> kBcs = {0.1, 0.224, 0.436, 0.7, 1.5};
  const std::array<uint16_t, 5> kVelocities = {600U, 1800U, 3100U, 4000U,
                                               5000U};
  const std::array<double, 5> kRanges = {10.0, 100.0, 500.0, 1000.0, 2000.0};
  for (const double kBc : kBcs) {
    for (const uint16_t kV : kVelocities) {
      for (const double kRange : kRanges) {
        const lob::Context kCtx = lob::Builder()
                                      .BallisticCoefficientPsi(kBc)
                                      .InitialVelocityFps(kV)
                                      .ZeroDistanceYds(kRange)
                                      .Build();
        const bool kOk = (kCtx.error == lob::ErrorT::kNone);
        const bool kFailed = (kCtx.error == lob::ErrorT::kZeroUnreachable);
        EXPECT_TRUE(kOk || kFailed)
            << "BC=" << kBc << " v=" << kV << " d=" << kRange
            << " error=" << static_cast<int>(kCtx.error);
        if (kOk) {
          EXPECT_FALSE(std::isnan(kCtx.zero_angle))
              << "BC=" << kBc << " v=" << kV << " d=" << kRange;
          EXPECT_GE(kCtx.zero_angle, -45.0 * 60.0)
              << "BC=" << kBc << " v=" << kV << " d=" << kRange;
          EXPECT_LE(kCtx.zero_angle, 45.0 * 60.0)
              << "BC=" << kBc << " v=" << kV << " d=" << kRange;
        }
      }
    }
  }
}

TEST(LobAPITest, MoaToMil) {
  const auto kA = lob::MoaT(5);
  const auto kB = lob::MilT(lob::MoaToMil(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::MoaT(kB).Value());
}

TEST(LobAPITest, MoaToDeg) {
  const auto kA = lob::MoaT(5);
  const auto kB = lob::DegreesT(lob::MoaToDeg(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::MoaT(kB).Value());
}

TEST(LobAPITest, MoaToIphy) {
  const auto kA = lob::MoaT(5);
  const auto kB = lob::IphyT(lob::MoaToIphy(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::MoaT(kB).Value());
}

TEST(LobAPITest, MoaToInch) {
  const auto kA = lob::MoaT(5);
  const auto kB = lob::MoaToInch(kA.Value(), 300);
  EXPECT_DOUBLE_EQ(lob::IphyT(kA).Value(), kB);
}

TEST(LobAPITest, MilToMoa) {
  const auto kA = lob::MilT(10);
  const auto kB = lob::MoaT(lob::MilToMoa(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::MilT(kB).Value());
}

TEST(LobAPITest, MilToDeg) {
  const auto kA = lob::MilT(10);
  const auto kB = lob::DegreesT(lob::MilToDeg(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::MilT(kB).Value());
}

TEST(LobAPITest, MilToIphy) {
  const auto kA = lob::MilT(10);
  const auto kB = lob::IphyT(lob::MilToIphy(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::MilT(kB).Value());
}

TEST(LobAPITest, MilToInch) {
  const auto kA = lob::MilT(10);
  const auto kB = lob::MilToInch(kA.Value(), 300);
  EXPECT_DOUBLE_EQ(lob::IphyT(kA).Value(), kB);
}

TEST(LobAPITest, DegToMoa) {
  const auto kA = lob::DegreesT(0.2);
  const auto kB = lob::MoaT(lob::DegToMoa(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::DegreesT(kB).Value());
}

TEST(LobAPITest, DegToMil) {
  const auto kA = lob::DegreesT(0.2);
  const auto kB = lob::MilT(lob::DegToMil(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::DegreesT(kB).Value());
}

TEST(LobAPITest, InchToMoa) {
  const auto kA = lob::IphyT(5);
  const auto kB = lob::MoaT(lob::InchToMoa(kA.Value(), 300));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::IphyT(kB).Value());
  ;
  EXPECT_DOUBLE_EQ(lob::InchToMoa(kA.Value(), 0.0), 0.0);
}

TEST(LobAPITest, InchToMil) {
  const auto kA = lob::IphyT(5);
  const auto kB = lob::MilT(lob::InchToMil(kA.Value(), 300));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::IphyT(kB).Value());
  EXPECT_DOUBLE_EQ(lob::InchToMil(kA.Value(), 0.0), 0.0);
}

TEST(LobAPITest, InchToDeg) {
  const auto kA = lob::IphyT(5);
  const auto kB = lob::DegreesT(lob::InchToDeg(kA.Value(), 300));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::IphyT(kB).Value());
}

TEST(LobAPITest, InchToDegZero) {
  const auto kA = lob::IphyT(5);
  const auto kB = lob::DegreesT(lob::InchToDeg(kA.Value(), 0.0));
  EXPECT_DOUBLE_EQ(0.0, lob::IphyT(kB).Value());
}

TEST(LobAPITest, JToFtLbs) {
  const auto kA = lob::JouleT(100);
  const auto kB = lob::FtLbsT(lob::JToFtLbs(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::JouleT(kB).Value());
}

TEST(LobAPITest, FtLbsToJ) {
  const auto kA = lob::FtLbsT(100);
  const auto kB = lob::JouleT(lob::FtLbsToJ(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::FtLbsT(kB).Value());
}

TEST(LobAPITest, MToYd) {
  const auto kA = lob::MeterT(100);
  const auto kB = lob::YardT(lob::MToYd(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::MeterT(kB).Value());
}

TEST(LobAPITest, YdToFt) {
  const auto kA = lob::YardT(100);
  const auto kB = lob::FeetT(lob::YdToFt(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::YardT(kB).Value());
}

TEST(LobAPITest, MToFt) {
  const auto kA = lob::MeterT(100);
  const auto kB = lob::FeetT(lob::MToFt(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::MeterT(kB).Value());
}

TEST(LobAPITest, FtToIn) {
  const auto kA = lob::FeetT(100);
  const auto kB = lob::InchT(lob::FtToIn(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::FeetT(kB).Value());
}

TEST(LobAPITest, MmToIn) {
  const auto kA = lob::MmT(100);
  const auto kB = lob::InchT(lob::MmToIn(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::MmT(kB).Value());
}

TEST(LobAPITest, CmToIn) {
  const auto kA = lob::CmT(100);
  const auto kB = lob::InchT(lob::CmToIn(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::CmT(kB).Value());
}

TEST(LobAPITest, YdToM) {
  const auto kA = lob::YardT(100);
  const auto kB = lob::MeterT(lob::YdToM(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::YardT(kB).Value());
}

TEST(LobAPITest, FtToM) {
  const auto kA = lob::FeetT(100);
  const auto kB = lob::MeterT(lob::FtToM(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::FeetT(kB).Value());
}

TEST(LobAPITest, FtToYd) {
  const auto kA = lob::FeetT(100);
  const auto kB = lob::YardT(lob::FtToYd(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::FeetT(kB).Value());
}

TEST(LobAPITest, InToMm) {
  const auto kA = lob::InchT(100);
  const auto kB = lob::MmT(lob::InToMm(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::InchT(kB).Value());
}

TEST(LobAPITest, InToCm) {
  const auto kA = lob::InchT(100);
  const auto kB = lob::CmT(lob::InToCm(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::InchT(kB).Value());
}

TEST(LobAPITest, InToFt) {
  const auto kA = lob::InchT(100);
  const auto kB = lob::FeetT(lob::InToFt(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::InchT(kB).Value());
}

TEST(LobAPITest, PaToInHg) {
  const auto kA = lob::PaT(100);
  const auto kB = lob::InHgT(lob::PaToInHg(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::PaT(kB).Value());
}

TEST(LobAPITest, MbarToInHg) {
  const auto kA = lob::MbarT(100);
  const auto kB = lob::InHgT(lob::MbarToInHg(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::MbarT(kB).Value());
}

TEST(LobAPITest, PsiToInHg) {
  const auto kA = lob::PsiT(100);
  const auto kB = lob::InHgT(lob::PsiToInHg(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::PsiT(kB).Value());
}

TEST(LobAPITest, LbsToGrain) {
  const auto kA = lob::LbsT(100);
  const auto kB = lob::GrainT(lob::LbsToGrain(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::LbsT(kB).Value());
}

TEST(LobAPITest, GToGrain) {
  const auto kA = lob::GramT(100);
  const auto kB = lob::GrainT(lob::GToGrain(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::GramT(kB).Value());
}

TEST(LobAPITest, KgToGrain) {
  const auto kA = lob::KgT(100);
  const auto kB = lob::GrainT(lob::KgToGrain(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::KgT(kB).Value());
}

TEST(LobAPITest, KgSqMToPmsi) {
  const auto kA = lob::KgsmT(100);
  const auto kB = lob::PmsiT(lob::KgSqMToPmsi(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::KgsmT(kB).Value());
}

TEST(LobAPITest, FpsToMps) {
  const auto kA = lob::FpsT(100);
  const auto kB = lob::MpsT(lob::FpsToMps(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::FpsT(kB).Value());
}

TEST(LobAPITest, MpsToFps) {
  const auto kA = lob::MpsT(100);
  const auto kB = lob::FpsT(lob::MpsToFps(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::MpsT(kB).Value());
}

TEST(LobAPITest, KphToMph) {
  const auto kA = lob::KphT(100);
  const auto kB = lob::MphT(lob::KphToMph(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::KphT(kB).Value());
}

TEST(LobAPITest, KnToMph) {
  const auto kA = lob::KnT(100);
  const auto kB = lob::MphT(lob::KnToMph(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::KnT(kB).Value());
}

TEST(LobAPITest, MsToS) {
  const auto kA = lob::MsecT(100);
  const auto kB = lob::SecT(lob::MsToS(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::MsecT(kB).Value());
}

TEST(LobAPITest, UsToS) {
  const auto kA = lob::UsecT(100);
  const auto kB = lob::SecT(lob::UsToS(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::UsecT(kB).Value());
}

TEST(LobAPITest, SToMs) {
  const auto kA = lob::SecT(100);
  const auto kB = lob::MsecT(lob::SToMs(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::SecT(kB).Value());
}

TEST(LobAPITest, SToUs) {
  const auto kA = lob::SecT(100);
  const auto kB = lob::UsecT(lob::SToUs(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::SecT(kB).Value());
}

TEST(LobAPITest, DegCToDegF) {
  const auto kA = lob::DegCT(100);
  const auto kB = lob::DegFT(lob::DegCToDegF(kA.Value()));
  EXPECT_DOUBLE_EQ(kA.Value(), lob::DegCT(kB).Value());
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity)
TEST(LobAPITest, ErrorTComparisonWithCEnum) {
  constexpr std::array<std::pair<lob::ErrorT, ::LobErrorT>,
                       kLobErrorNumberOfErrors>
      kErrors = {
          {{lob::ErrorT::kNone, ::kLobErrorNone},
           {lob::ErrorT::kAirPressureOOR, ::kLobErrorAirPressureOOR},
           {lob::ErrorT::kAltitudeOfBarometerOOR,
            ::kLobErrorAltitudeOfBarometerOOR},
           {lob::ErrorT::kAltitudeOfFiringSiteOOR,
            ::kLobErrorAltitudeOfFiringSiteOOR},
           {lob::ErrorT::kAltitudeOfThermometerOOR,
            ::kLobErrorAltitudeOfThermometerOOR},
           {lob::ErrorT::kAzimuthOOR, ::kLobErrorAzimuthOOR},
           {lob::ErrorT::kBallisticCoefficientOOR,
            ::kLobErrorBallisticCoefficientOOR},
           {lob::ErrorT::kBallisticCoefficientRequired,
            ::kLobErrorBallisticCoefficientRequired},
           {lob::ErrorT::kBaseDiameterOOR, ::kLobErrorBaseDiameterOOR},
           {lob::ErrorT::kBcBandsInvalid, ::kLobErrorBcBandsInvalid},
           {lob::ErrorT::kBcBandsNotMonotonic, ::kLobErrorBcBandsNotMonotonic},
           {lob::ErrorT::kBcBandsTooShort, ::kLobErrorBcBandsTooShort},
           {lob::ErrorT::kDiameterOOR, ::kLobErrorDiameterOOR},
           {lob::ErrorT::kHumidityOOR, ::kLobErrorHumidityOOR},
           {lob::ErrorT::kInitialVelocityRequired,
            ::kLobErrorInitialVelocityRequired},
           {lob::ErrorT::kInternalError, ::kLobErrorInternalError},
           {lob::ErrorT::kLatitudeOOR, ::kLobErrorLatitudeOOR},
           {lob::ErrorT::kLaunchAngleRequired, ::kLobErrorLaunchAngleRequired},
           {lob::ErrorT::kLengthOOR, ::kLobErrorLengthOOR},
           {lob::ErrorT::kMachDragTableInvalid,
            ::kLobErrorMachDragTableInvalid},
           {lob::ErrorT::kMachDragTableNotMonotonic,
            ::kLobErrorMachDragTableNotMonotonic},
           {lob::ErrorT::kMachDragTableTooShort,
            ::kLobErrorMachDragTableTooShort},
           {lob::ErrorT::kMassOOR, ::kLobErrorMassOOR},
           {lob::ErrorT::kMaximumTimeOOR, ::kLobErrorMaximumTimeOOR},
           {lob::ErrorT::kMeplatDiameterOOR, ::kLobErrorMeplatDiameterOOR},
           {lob::ErrorT::kNoseLengthOOR, ::kLobErrorNoseLengthOOR},
           {lob::ErrorT::kNotFormed, ::kLobErrorNotFormed},
           {lob::ErrorT::kOgiveRtROOR, ::kLobErrorOgiveRtROOR},
           {lob::ErrorT::kRangeAngleOOR, ::kLobErrorRangeAngleOOR},
           {lob::ErrorT::kSplineCoefsInvalid, ::kLobErrorSplineCoefsInvalid},
           {lob::ErrorT::kTailLengthOOR, ::kLobErrorTailLengthOOR},
           {lob::ErrorT::kWindHeadingOOR, ::kLobErrorWindHeadingOOR},
           {lob::ErrorT::kWindProfileInvalid, ::kLobErrorWindProfileInvalid},
           {lob::ErrorT::kWindProfileNotMonotonic,
            ::kLobErrorWindProfileNotMonotonic},
           {lob::ErrorT::kWindProfileTooLong, ::kLobErrorWindProfileTooLong},
           {lob::ErrorT::kZeroAngleOOR, ::kLobErrorZeroAngleOOR},
           {lob::ErrorT::kZeroDistanceOOR, ::kLobErrorZeroDistanceOOR},
           {lob::ErrorT::kZeroUnreachable, ::kLobErrorZeroUnreachable}}};
  static_assert(
      kErrors.size() == static_cast<size_t>(::kLobErrorNumberOfErrors),
      "Error enumeration changed; update the pair table above");
  for (const auto& error : kErrors) {
    EXPECT_TRUE(error.first == error.second)
        << "error=" << static_cast<int>(error.first);
    EXPECT_TRUE(error.second == error.first)
        << "error=" << static_cast<int>(error.first);
    EXPECT_FALSE(error.first != error.second)
        << "error=" << static_cast<int>(error.first);
    EXPECT_FALSE(error.second != error.first)
        << "error=" << static_cast<int>(error.first);
  }
}

TEST(LobAPITest, CEnumBCAtmosphereOverload) {
  const double kTestBC = 0.436;
  const uint16_t kTestMuzzleVelocity = 3100U;
  const double kTestZeroAngle = 6.11;
  const lob::Context kResult = lob::Builder()
                                   .BallisticCoefficientPsi(kTestBC)
                                   .BCAtmosphere(1)
                                   .InitialVelocityFps(kTestMuzzleVelocity)
                                   .ZeroAngleMOA(kTestZeroAngle)
                                   .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kNone);
}

TEST(LobAPITest, CEnumBCDragFunctionOverload) {
  const double kTestBC = 0.436;
  const uint16_t kTestMuzzleVelocity = 3100U;
  const double kTestZeroAngle = 6.11;
  const lob::Context kResult = lob::Builder()
                                   .BallisticCoefficientPsi(kTestBC)
                                   .BCDragFunction(1)
                                   .InitialVelocityFps(kTestMuzzleVelocity)
                                   .ZeroAngleMOA(kTestZeroAngle)
                                   .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kNone);
}

TEST(LobAPITest, CEnumWindHeadingOverload) {
  const double kTestBC = 0.436;
  const uint16_t kTestMuzzleVelocity = 3100U;
  const double kTestZeroAngle = 6.11;
  const lob::Context kResult = lob::Builder()
                                   .BallisticCoefficientPsi(kTestBC)
                                   .WindHeading(12)
                                   .InitialVelocityFps(kTestMuzzleVelocity)
                                   .ZeroAngleMOA(kTestZeroAngle)
                                   .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kNone);
}

TEST(LobAPITest, SingleRangeSolveOverload) {
  const double kTestBC = 0.436;
  const uint16_t kTestMuzzleVelocity = 3100U;
  const double kTestZeroAngle = 6.11;
  const lob::Context kResult = lob::Builder()
                                   .BallisticCoefficientPsi(kTestBC)
                                   .InitialVelocityFps(kTestMuzzleVelocity)
                                   .ZeroAngleMOA(kTestZeroAngle)
                                   .Build();
  EXPECT_EQ(kResult.error, lob::ErrorT::kNone);
  const uint32_t kRange = 30U;
  lob::Output out;
  const auto kSize = lob::Solve(kResult, kRange, &out);
  EXPECT_EQ(kSize, 1);
  EXPECT_TRUE(std::isfinite(out.range));
  EXPECT_TRUE(std::isfinite(out.elevation));
  EXPECT_TRUE(std::isfinite(out.time_of_flight));
}

namespace {

void ExpectStopsAtLaunch(const lob::Context& ctx, uint16_t expected_velocity,
                         const uint32_t* pranges, size_t count, bool elr) {
  std::array<lob::Output, 2> outs{};
  const size_t kSolved = elr ? lob::SolveELR(ctx, pranges, outs.data(), count)
                             : lob::Solve(ctx, pranges, outs.data(), count);
  EXPECT_EQ(kSolved, 1U);
  EXPECT_EQ(outs[0].range, 0U);
  EXPECT_EQ(outs[0].velocity, expected_velocity);
  EXPECT_DOUBLE_EQ(outs[0].time_of_flight, 0.0);
  EXPECT_TRUE(std::isfinite(outs[0].elevation));
  EXPECT_TRUE(std::isfinite(outs[0].deflection));
}

void ExpectAllRangeShapesStopAtLaunch(const lob::Context& ctx,
                                      uint16_t expected_velocity) {
  const std::array<uint32_t, 2> kNonZero = {300U, 600U};
  const std::array<uint32_t, 2> kZeroThenPositive = {0U, 300U};
  const std::array<uint32_t, 1> kZeroOnly = {0U};

  for (const bool kElr : {false, true}) {
    ExpectStopsAtLaunch(ctx, expected_velocity, kNonZero.data(),
                        kNonZero.size(), kElr);
    ExpectStopsAtLaunch(ctx, expected_velocity, kZeroThenPositive.data(),
                        kZeroThenPositive.size(), kElr);
    ExpectStopsAtLaunch(ctx, expected_velocity, kZeroOnly.data(),
                        kZeroOnly.size(), kElr);
  }
}

}  // namespace

TEST(LobAPITest, MinimumSpeedAtOrAboveLaunchStopsAtLaunch) {
  const double kTestBC = 0.436;
  const uint16_t kMuzzleVelocity = 2700U;
  const double kTestZeroAngle = 6.11;
  const std::array<uint16_t, 2> kMinSpeeds = {kMuzzleVelocity,
                                              static_cast<uint16_t>(3200U)};

  for (const uint16_t kMinSpeed : kMinSpeeds) {
    const lob::Context kCtx = lob::Builder()
                                  .BallisticCoefficientPsi(kTestBC)
                                  .InitialVelocityFps(kMuzzleVelocity)
                                  .ZeroAngleMOA(kTestZeroAngle)
                                  .MinimumSpeed(kMinSpeed)
                                  .Build();
    ASSERT_EQ(kCtx.error, lob::ErrorT::kNone);
    ExpectAllRangeShapesStopAtLaunch(kCtx, kMuzzleVelocity);
  }
}

TEST(LobAPITest, MinimumEnergyAtOrAboveLaunchStopsAtLaunch) {
  const double kTestBC = 0.436;
  const uint16_t kMuzzleVelocity = 2700U;
  const double kMassGrains = 168.0;
  const double kTestZeroAngle = 6.11;
  const std::array<uint16_t, 2> kMinEnergies = {5000U, 65535U};

  for (const uint16_t kMinEnergy : kMinEnergies) {
    const lob::Context kCtx = lob::Builder()
                                  .BallisticCoefficientPsi(kTestBC)
                                  .InitialVelocityFps(kMuzzleVelocity)
                                  .MassGrains(kMassGrains)
                                  .ZeroAngleMOA(kTestZeroAngle)
                                  .MinimumEnergy(kMinEnergy)
                                  .Build();
    ASSERT_EQ(kCtx.error, lob::ErrorT::kNone);
    ASSERT_GE(kCtx.minimum_speed, kMuzzleVelocity);
    ExpectAllRangeShapesStopAtLaunch(kCtx, kMuzzleVelocity);
  }
}

TEST(LobAPITest, MinimumSpeedAboveLaunchWithStallTerminates) {
  const double kLowBC = 0.05;
  const uint16_t kMuzzleVelocity = 500U;
  const uint16_t kMinSpeedAboveLaunch = 600U;
  const double kSteepUphillDeg = 80.0;
  const uint32_t kFarRange = 50000U;

  const lob::Context kCtx = lob::Builder()
                                .BallisticCoefficientPsi(kLowBC)
                                .InitialVelocityFps(kMuzzleVelocity)
                                .ZeroAngleMOA(0.0)
                                .RangeAngleDeg(kSteepUphillDeg)
                                .MinimumSpeed(kMinSpeedAboveLaunch)
                                .Build();
  ASSERT_EQ(kCtx.error, lob::ErrorT::kNone);

  lob::Output fast_out{};
  EXPECT_EQ(lob::Solve(kCtx, kFarRange, &fast_out), 1U);
  EXPECT_EQ(fast_out.range, 0U);
  EXPECT_EQ(fast_out.velocity, kMuzzleVelocity);
  EXPECT_DOUBLE_EQ(fast_out.time_of_flight, 0.0);

  lob::Output elr_out{};
  EXPECT_EQ(lob::SolveELR(kCtx, kFarRange, &elr_out), 1U);
  EXPECT_EQ(elr_out.range, 0U);
  EXPECT_EQ(elr_out.velocity, kMuzzleVelocity);
  EXPECT_DOUBLE_EQ(elr_out.time_of_flight, 0.0);
}

TEST(LobAPITest, MaximumTimeZeroStopsAtLaunch) {
  const double kTestBC = 0.436;
  const uint16_t kMuzzleVelocity = 2700U;
  const double kTestZeroAngle = 6.11;
  const lob::Context kCtx = lob::Builder()
                                .BallisticCoefficientPsi(kTestBC)
                                .InitialVelocityFps(kMuzzleVelocity)
                                .ZeroAngleMOA(kTestZeroAngle)
                                .MaximumTime(0.0)
                                .Build();
  ASSERT_EQ(kCtx.error, lob::ErrorT::kNone);

  const std::array<uint32_t, 2> kNonZero = {300U, 600U};
  const std::array<uint32_t, 2> kZeroThenPositive = {0U, 300U};
  std::array<lob::Output, 2> outs{};

  EXPECT_EQ(lob::Solve(kCtx, kNonZero, &outs), 1U);
  EXPECT_EQ(outs[0].range, 0U);
  EXPECT_DOUBLE_EQ(outs[0].time_of_flight, 0.0);

  outs = {};
  EXPECT_EQ(lob::SolveELR(kCtx, kZeroThenPositive, &outs), 1U);
  EXPECT_EQ(outs[0].range, 0U);
  EXPECT_DOUBLE_EQ(outs[0].time_of_flight, 0.0);
}

TEST(LobAPITest, CoarseStepTerminalRowRemainsMonotonicWithRequestedRange) {
  constexpr double kLowBC = 0.08;
  constexpr uint16_t kMuzzleVelocity = 2700U;
  constexpr uint16_t kCoarseStepIn = 7200U;  // 600 ft step
  constexpr double kZeroAngle = 5.0;
  constexpr uint32_t kMidRangeFt = 300U;
  constexpr uint32_t kEndRangeFt = 600U;
  constexpr double kMaxTimeTolSec = 1e-4;

  // Probe the exact dense TOF and velocity at 300 ft so we can place max_time
  // and minimum_speed crossings just beyond 300 ft inside the same 600 ft step.
  const lob::Context kBaseCtx = lob::Builder()
                                    .BallisticCoefficientPsi(kLowBC)
                                    .InitialVelocityFps(kMuzzleVelocity)
                                    .ZeroAngleMOA(kZeroAngle)
                                    .StepSize(kCoarseStepIn)
                                    .Build();
  ASSERT_EQ(kBaseCtx.error, lob::ErrorT::kNone);
  const std::array<uint32_t, 2> kRanges = {kMidRangeFt, kEndRangeFt};
  std::array<lob::Output, 2> base_outs{};
  ASSERT_EQ(lob::Solve(kBaseCtx, kRanges, &base_outs), 2U);

  // max_time slightly past TOF at 300 ft (where linear Lerp would land < 300).
  constexpr double kTimeDeltaSec = 0.005;
  const double kMaxTimeSec = base_outs[0].time_of_flight + kTimeDeltaSec;
  const lob::Context kTimeCtx = lob::Builder()
                                    .BallisticCoefficientPsi(kLowBC)
                                    .InitialVelocityFps(kMuzzleVelocity)
                                    .ZeroAngleMOA(kZeroAngle)
                                    .StepSize(kCoarseStepIn)
                                    .MaximumTime(kMaxTimeSec)
                                    .Build();
  ASSERT_EQ(kTimeCtx.error, lob::ErrorT::kNone);
  std::array<lob::Output, 2> time_outs{};
  ASSERT_EQ(lob::Solve(kTimeCtx, kRanges, &time_outs), 2U);
  EXPECT_EQ(time_outs[0].range, kMidRangeFt);
  EXPECT_GE(time_outs[1].range, time_outs[0].range);
  EXPECT_LT(time_outs[1].range, kEndRangeFt);
  EXPECT_NEAR(time_outs[1].time_of_flight, kMaxTimeSec, kMaxTimeTolSec);

  // minimum_speed slightly below velocity at 300 ft inside the same step.
  constexpr uint16_t kSpeedDropFps = 10U;
  const auto kMinSpeed =
      static_cast<uint16_t>(base_outs[0].velocity - kSpeedDropFps);
  const lob::Context kSpeedCtx = lob::Builder()
                                     .BallisticCoefficientPsi(kLowBC)
                                     .InitialVelocityFps(kMuzzleVelocity)
                                     .ZeroAngleMOA(kZeroAngle)
                                     .StepSize(kCoarseStepIn)
                                     .MinimumSpeed(kMinSpeed)
                                     .Build();
  ASSERT_EQ(kSpeedCtx.error, lob::ErrorT::kNone);
  std::array<lob::Output, 2> speed_outs{};
  ASSERT_EQ(lob::Solve(kSpeedCtx, kRanges, &speed_outs), 2U);
  EXPECT_EQ(speed_outs[0].range, kMidRangeFt);
  EXPECT_GE(speed_outs[1].range, speed_outs[0].range);
  EXPECT_LT(speed_outs[1].range, kEndRangeFt);
}

TEST(LobAPITest,
     SteepDropMidStepDoesNotOvershootRequestedRangeOrCorruptInverse) {
  constexpr double kLowBC = 0.05;
  constexpr uint16_t kMuzzleVelocity = 100U;
  constexpr double kDownwardLaunchMoa = -2400.0;  // -40 deg (|vy| < 3*vx)
  constexpr uint16_t kCoarseStepIn = 3600U;       // 300 ft step
  constexpr double kLargeMaxTimeSec = 100.0;
  constexpr uint32_t kRequestedRangeFt = 250U;

  // Low-velocity downward shot crosses steep drop (|vy| > 3*vx) inside the
  // first 300 ft step before reaching 250 ft while staying above minimum_speed
  // (0) and below max_time.
  const lob::Context kCtx = lob::Builder()
                                .BallisticCoefficientPsi(kLowBC)
                                .InitialVelocityFps(kMuzzleVelocity)
                                .ZeroAngleMOA(kDownwardLaunchMoa)
                                .MinimumSpeed(0U)
                                .MaximumTime(kLargeMaxTimeSec)
                                .StepSize(kCoarseStepIn)
                                .Build();
  ASSERT_EQ(kCtx.error, lob::ErrorT::kNone);

  lob::Output out{};
  ASSERT_EQ(lob::Solve(kCtx, kRequestedRangeFt, &out), 1U);
  EXPECT_GT(out.range, 0U);
  EXPECT_LT(out.range, kRequestedRangeFt);

  lob::Output inv_out{};
  EXPECT_EQ(lob::SolveInverse(kCtx, kRequestedRangeFt, &inv_out), 0U);
}

TEST(LobAPITest, InteriorSpeedDipTerminatesWithoutEmittingBelowMinimumSpeed) {
  constexpr double kHighBC = 1.0;
  constexpr uint16_t kMuzzleVelocity = 200U;
  constexpr double kHighLaunchMoa = 2700.0;   // 45 deg
  constexpr uint16_t kCoarseStepIn = 14400U;  // 1200 ft step
  constexpr double kLargeMaxTimeSec = 100.0;
  constexpr uint32_t kApexRangeFt = 600U;
  constexpr uint32_t kEndRangeFt = 1200U;

  // High-angle shot slows through apex near 600 ft, then accelerates under
  // gravity back above apex speed by the 1200 ft step endpoint.
  const lob::Context kBaseCtx = lob::Builder()
                                    .BallisticCoefficientPsi(kHighBC)
                                    .InitialVelocityFps(kMuzzleVelocity)
                                    .ZeroAngleMOA(kHighLaunchMoa)
                                    .MinimumSpeed(0U)
                                    .MaximumTime(kLargeMaxTimeSec)
                                    .StepSize(kCoarseStepIn)
                                    .Build();
  ASSERT_EQ(kBaseCtx.error, lob::ErrorT::kNone);

  const std::array<uint32_t, 2> kRanges = {kApexRangeFt, kEndRangeFt};
  std::array<lob::Output, 2> base_outs{};
  ASSERT_EQ(lob::Solve(kBaseCtx, kRanges, &base_outs), 2U);
  ASSERT_LT(base_outs[0].velocity, base_outs[1].velocity);

  const auto kMidMinSpeed = static_cast<uint16_t>(
      (base_outs[0].velocity + base_outs[1].velocity) / 2U);
  ASSERT_GT(kMidMinSpeed, base_outs[0].velocity);
  ASSERT_LT(kMidMinSpeed, base_outs[1].velocity);
  ASSERT_LT(kMidMinSpeed, kMuzzleVelocity);

  const lob::Context kDipCtx = lob::Builder()
                                   .BallisticCoefficientPsi(kHighBC)
                                   .InitialVelocityFps(kMuzzleVelocity)
                                   .ZeroAngleMOA(kHighLaunchMoa)
                                   .MinimumSpeed(kMidMinSpeed)
                                   .MaximumTime(kLargeMaxTimeSec)
                                   .StepSize(kCoarseStepIn)
                                   .Build();
  ASSERT_EQ(kDipCtx.error, lob::ErrorT::kNone);

  std::array<lob::Output, 2> dip_outs{};
  ASSERT_EQ(lob::Solve(kDipCtx, kRanges, &dip_outs), 1U);
  EXPECT_LT(dip_outs[0].range, kApexRangeFt);
  EXPECT_GE(dip_outs[0].velocity, kMidMinSpeed - 1U);
}

TEST(LobAPITest, SolveRangesStepGuardTerminates) {
  constexpr double kHighBC = 1e5;
  constexpr uint16_t kVelocityFps = 10000U;
  constexpr double kSteepDownhillDeg = -89.0;
  constexpr uint16_t kFineStepIn = 1U;
  constexpr uint32_t kFarRangeFt = 15000U;

  // Downhill -89 deg near-zero-drag trajectory with 1-inch step never drops or
  // stalls within 15,000 ft (180,000 steps > 100,000 step guard).
  const lob::Context kCtx = lob::Builder()
                                .BallisticCoefficientPsi(kHighBC)
                                .InitialVelocityFps(kVelocityFps)
                                .ZeroAngleMOA(0.0)
                                .RangeAngleDeg(kSteepDownhillDeg)
                                .StepSize(kFineStepIn)
                                .Build();
  ASSERT_EQ(kCtx.error, lob::ErrorT::kNone);

  lob::Output out{};
  EXPECT_EQ(lob::Solve(kCtx, kFarRangeFt, &out), 0U);
}

TEST(LobApiTest, BuilderSelfAssignment) {
  constexpr double kTestBc = 0.436;
  constexpr uint16_t kTestVelocity = 3100U;
  constexpr double kTestZeroMoa = 6.11;

  lob::Builder builder;
  builder.BallisticCoefficientPsi(kTestBc)
      .InitialVelocityFps(kTestVelocity)
      .ZeroAngleMOA(kTestZeroMoa);
  const lob::Context kExpected = builder.Build();
  ASSERT_EQ(kExpected.error, lob::ErrorT::kNone);

  const lob::Builder& copy_ref = builder;
  builder = copy_ref;
  const lob::Context kAfterCopy = builder.Build();
  EXPECT_EQ(kAfterCopy.error, kExpected.error);
  EXPECT_DOUBLE_EQ(kAfterCopy.drag_coeff, kExpected.drag_coeff);
  EXPECT_DOUBLE_EQ(kAfterCopy.velocity, kExpected.velocity);
  EXPECT_DOUBLE_EQ(kAfterCopy.zero_angle, kExpected.zero_angle);

  lob::Builder& move_ref = builder;
  builder = std::move(move_ref);
  const lob::Context kAfterMove = builder.Build();
  EXPECT_EQ(kAfterMove.error, kExpected.error);
  EXPECT_DOUBLE_EQ(kAfterMove.drag_coeff, kExpected.drag_coeff);
  EXPECT_DOUBLE_EQ(kAfterMove.velocity, kExpected.velocity);
  EXPECT_DOUBLE_EQ(kAfterMove.zero_angle, kExpected.zero_angle);
}

TEST(LobAPITest, SameStepMultipleTerminationsPickEarliestRangeInBothOrders) {
  constexpr double kLowBC = 0.08;
  constexpr uint16_t kMuzzleVelocity = 2700U;
  constexpr uint16_t kCoarseStepIn = 7200U;  // 600 ft step
  constexpr double kZeroAngle = 5.0;
  constexpr uint32_t kEarlyProbeFt = 250U;
  constexpr uint32_t kLateProbeFt = 400U;
  constexpr uint32_t kMidpointRangeFt = 325U;
  constexpr uint32_t kFarRangeFt = 1000U;
  constexpr double kTimeTolSec = 1e-3;
  constexpr double kSpeedTolFps = 2.0;

  const lob::Context kBaseCtx = lob::Builder()
                                    .BallisticCoefficientPsi(kLowBC)
                                    .InitialVelocityFps(kMuzzleVelocity)
                                    .ZeroAngleMOA(kZeroAngle)
                                    .StepSize(kCoarseStepIn)
                                    .Build();
  ASSERT_EQ(kBaseCtx.error, lob::ErrorT::kNone);
  const std::array<uint32_t, 2> kProbeRanges = {kEarlyProbeFt, kLateProbeFt};
  std::array<lob::Output, 2> base_outs{};
  ASSERT_EQ(lob::Solve(kBaseCtx, kProbeRanges, &base_outs), 2U);

  const double kEarlyTimeSec = base_outs[0].time_of_flight;
  const double kLateTimeSec = base_outs[1].time_of_flight;
  const auto kEarlySpeedFps =
      static_cast<uint16_t>(std::lround(base_outs[0].velocity));
  const auto kLateSpeedFps =
      static_cast<uint16_t>(std::lround(base_outs[1].velocity));
  ASSERT_LT(kEarlyTimeSec, kLateTimeSec);
  ASSERT_GT(kEarlySpeedFps, kLateSpeedFps);

  // max_time triggers at ~250 ft, min_speed triggers at ~400 ft inside [0,
  // 600] ft -> candidate (min_speed) is farther than terminal (max_time).
  const lob::Context kTimeFirstCtx = lob::Builder()
                                         .BallisticCoefficientPsi(kLowBC)
                                         .InitialVelocityFps(kMuzzleVelocity)
                                         .ZeroAngleMOA(kZeroAngle)
                                         .StepSize(kCoarseStepIn)
                                         .MaximumTime(kEarlyTimeSec)
                                         .MinimumSpeed(kLateSpeedFps)
                                         .Build();
  ASSERT_EQ(kTimeFirstCtx.error, lob::ErrorT::kNone);
  lob::Output time_first_out{};
  ASSERT_EQ(lob::Solve(kTimeFirstCtx, kFarRangeFt, &time_first_out), 1U);
  EXPECT_LT(time_first_out.range, kMidpointRangeFt);
  EXPECT_NEAR(time_first_out.time_of_flight, kEarlyTimeSec, kTimeTolSec);

  // min_speed triggers at ~250 ft, max_time triggers at ~400 ft inside [0,
  // 600] ft -> candidate (min_speed) is earlier than terminal (max_time).
  const lob::Context kSpeedFirstCtx = lob::Builder()
                                          .BallisticCoefficientPsi(kLowBC)
                                          .InitialVelocityFps(kMuzzleVelocity)
                                          .ZeroAngleMOA(kZeroAngle)
                                          .StepSize(kCoarseStepIn)
                                          .MaximumTime(kLateTimeSec)
                                          .MinimumSpeed(kEarlySpeedFps)
                                          .Build();
  ASSERT_EQ(kSpeedFirstCtx.error, lob::ErrorT::kNone);
  lob::Output speed_first_out{};
  ASSERT_EQ(lob::Solve(kSpeedFirstCtx, kFarRangeFt, &speed_first_out), 1U);
  EXPECT_LT(speed_first_out.range, kMidpointRangeFt);
  EXPECT_NEAR(speed_first_out.velocity, static_cast<double>(kEarlySpeedFps),
              kSpeedTolFps);
}

TEST(LobAPITest, SteepUphillHeadwindStallTerminatesMidFlight) {
  constexpr double kLowBC = 0.05;
  constexpr uint16_t kMuzzleVelocity = 60U;
  constexpr double kSteepUphillDeg = 80.0;
  constexpr double kHeadwindMph = 100.0;
  constexpr double kHeadwindDeg = 180.0;
  constexpr uint16_t kStepSizeIn = 36U;
  constexpr uint32_t kFarRangeFt = 500U;

  const lob::Context kCtx = lob::Builder()
                                .BallisticCoefficientPsi(kLowBC)
                                .InitialVelocityFps(kMuzzleVelocity)
                                .ZeroAngleMOA(0.0)
                                .RangeAngleDeg(kSteepUphillDeg)
                                .WindSpeedMph(kHeadwindMph)
                                .WindHeadingDeg(kHeadwindDeg)
                                .MinimumSpeed(0U)
                                .StepSize(kStepSizeIn)
                                .Build();
  ASSERT_EQ(kCtx.error, lob::ErrorT::kNone);

  lob::Output out{};
  ASSERT_EQ(lob::Solve(kCtx, kFarRangeFt, &out), 1U);
  EXPECT_GT(out.range, 0U);
  EXPECT_LT(out.range, kFarRangeFt);
}

TEST(LobAPITest, SolveELRClampsSpeedOfSoundAtExtremeAltitude) {
  constexpr double kHighBC = 1e5;
  constexpr uint16_t kVelocityFps = 65535U;
  constexpr double kHighLaunchMoa = 2700.0;  // 45 deg
  constexpr double kColdTempDegF = -190.0;
  constexpr uint32_t kTargetRangeFt = 200000U;

  // High-angle shot in -190 F air climbs past u > 8.1 where linearized
  // lapse speed-of-sound ratio drops below the 0.05 floor.
  const lob::Context kCtx = lob::Builder()
                                .BallisticCoefficientPsi(kHighBC)
                                .InitialVelocityFps(kVelocityFps)
                                .ZeroAngleMOA(kHighLaunchMoa)
                                .TemperatureDegF(kColdTempDegF)
                                .Build();
  ASSERT_EQ(kCtx.error, lob::ErrorT::kNone);

  lob::Output out{};
  ASSERT_EQ(lob::SolveELR(kCtx, kTargetRangeFt, &out), 1U);
  EXPECT_TRUE(std::isfinite(out.elevation));
  EXPECT_TRUE(std::isfinite(out.time_of_flight));
  EXPECT_GT(out.velocity, 0U);
}

namespace {

using SmokeSolveFn = size_t (*)(const lob::Context&,
                                const std::array<uint32_t, 4>&,
                                std::array<lob::Output, 4>*);

// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void VerifyMonotonicSolver(const lob::Context& ctx,
                           const std::array<uint32_t, 4>& ranges,
                           SmokeSolveFn solve_fn) {
  std::array<lob::Output, 4> outs{};
  const size_t kCount = solve_fn(ctx, ranges, &outs);
  ASSERT_GT(kCount, 0U);
  for (size_t idx = 0; idx < kCount; ++idx) {
    const lob::Output& curr = outs.at(idx);
    EXPECT_TRUE(std::isfinite(curr.elevation));
    EXPECT_TRUE(std::isfinite(curr.deflection));
    EXPECT_TRUE(std::isfinite(curr.time_of_flight));
    EXPECT_GE(curr.time_of_flight, 0.0);
    if (idx > 0U) {
      const lob::Output& prev = outs.at(idx - 1U);
      EXPECT_GE(curr.range, prev.range);
      EXPECT_GE(curr.time_of_flight, prev.time_of_flight);
    }
  }
}

}  // namespace

TEST(LobAPITest, CoarseStepTimeOfFlightRemainsMonotonic) {
  constexpr double kBc = 0.44609375;
  constexpr uint16_t kVelocityFps = 255U;
  constexpr double kZeroDistYds = 19.45495605921721;
  constexpr uint16_t kMaxStepIn = 65535U;
  constexpr uint32_t kRange300Ft = 300U;
  constexpr uint32_t kRange900Ft = 900U;
  constexpr uint32_t kRange3000Ft = 3000U;

  // Reproducer from live fuzz soak (repro_hermite_negative_tof): a huge step
  // with steep deceleration previously caused cubic Hermite interpolation to
  // drive time_of_flight negative or non-monotonic.
  const lob::Context kCtx = lob::Builder()
                                .BallisticCoefficientPsi(kBc)
                                .BCDragFunction(lob::DragFunctionT::kG1)
                                .InitialVelocityFps(kVelocityFps)
                                .ZeroDistanceYds(kZeroDistYds)
                                .StepSize(kMaxStepIn)
                                .Build();
  ASSERT_EQ(kCtx.error, lob::ErrorT::kNone);

  const std::array<uint32_t, 4> kRanges = {0U, kRange300Ft, kRange900Ft,
                                           kRange3000Ft};
  const std::array<SmokeSolveFn, 4> kSolvers = {
      [](const lob::Context& ctx, const std::array<uint32_t, 4>& rng,
         std::array<lob::Output, 4>* out) { return lob::Solve(ctx, rng, out); },
      [](const lob::Context& ctx, const std::array<uint32_t, 4>& rng,
         std::array<lob::Output, 4>* out) {
        return lob::SolveELR(ctx, rng, out);
      },
      [](const lob::Context& ctx, const std::array<uint32_t, 4>& rng,
         std::array<lob::Output, 4>* out) {
        return lob::SolveInverse(ctx, rng, out);
      },
      [](const lob::Context& ctx, const std::array<uint32_t, 4>& rng,
         std::array<lob::Output, 4>* out) {
        return lob::SolveInverseELR(ctx, rng, out);
      }};

  for (const SmokeSolveFn solver_fn : kSolvers) {
    VerifyMonotonicSolver(kCtx, kRanges, solver_fn);
  }
}

TEST(LobApiTest, ContextAccessorsMatchStoredFieldsAndExportSpline) {
  const lob::Context kCtx = lob::Builder()
                                .BallisticCoefficientPsi(0.275)
                                .BCDragFunction(lob::DragFunctionT::kG7)
                                .InitialVelocityFps(2850.0)
                                .ZeroAngleMOA(5.0)
                                .DiameterInch(0.264)
                                .MassGrains(140.0)
                                .LengthInch(1.38)
                                .TwistInchesPerTurn(8.0)
                                .WindHeading(lob::ClockAngleT::kIII)
                                .WindSpeedMph(10.0)
                                .AltitudeOfFiringSiteFt(5000.0)
                                .TemperatureDegF(20.0)
                                .RelativeHumidityPercent(80.0)
                                .Build();
  ASSERT_EQ(kCtx.error, lob::ErrorT::kNone);

  EXPECT_DOUBLE_EQ(lob::ContextSpeedOfSoundFps(kCtx), kCtx.speed_of_sound);
  EXPECT_GT(lob::ContextAirDensityLbsPerCuFt(kCtx), 0.0);
  EXPECT_DOUBLE_EQ(lob::ContextGravityFpsSq(kCtx),
                   std::hypot(kCtx.gravity.x, kCtx.gravity.y));
  EXPECT_DOUBLE_EQ(lob::ContextZeroAngleMoa(kCtx), kCtx.zero_angle);
  EXPECT_DOUBLE_EQ(lob::ContextZeroAzimuthMoa(kCtx), kCtx.zero_azimuth);
  EXPECT_DOUBLE_EQ(lob::ContextStabilityFactor(kCtx), kCtx.stability_factor);
  EXPECT_DOUBLE_EQ(lob::ContextAerodynamicJumpMoa(kCtx), kCtx.aerodynamic_jump);

  std::array<float, lob::kLobCoeffsSize> coefs{};
  EXPECT_EQ(
      lob::ContextSplineCoefficients(
          kCtx, static_cast<std::array<float, lob::kLobCoeffsSize>*>(nullptr)),
      0U);
  EXPECT_EQ(lob::ContextSplineCoefficients(kCtx, &coefs), lob::kLobCoeffsSize);
  EXPECT_EQ(coefs, kCtx.drags);

  std::array<float, lob::kLobCoeffsSize> raw_coefs{};
  EXPECT_EQ(
      lob::ContextSplineCoefficients(kCtx, raw_coefs.data(), raw_coefs.size()),
      lob::kLobCoeffsSize);
  EXPECT_EQ(raw_coefs, kCtx.drags);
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