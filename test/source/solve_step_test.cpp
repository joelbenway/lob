// Copyright (c) 2025  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

#include "solve_step.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

#include "cartesian.hpp"
#include "eng_units.hpp"
#include "lob/lob.h"
#include "ode.hpp"
#include "splines.hpp"

namespace tests {
namespace {

constexpr double kTestBC = 0.436;
constexpr uint16_t kTestMuzzleVelocity = 3100U;
constexpr double kTestZeroAngle = 6.11;

LobContext BuildContext(uint16_t step_size_in) {
  LobBuilder builder{};
  LobBuilderInit(&builder);
  LobBuilderBallisticCoefficientPsi(&builder, kTestBC);
  LobBuilderInitialVelocityFps(&builder, kTestMuzzleVelocity);
  LobBuilderZeroAngleMOA(&builder, kTestZeroAngle);
  LobBuilderStepSize(&builder, step_size_in);
  LobContext ctx{};
  LobBuilderBuild(&builder, &ctx);
  EXPECT_EQ(ctx.error, kLobErrorNone);
  LobBuilderDestroy(&builder);
  return ctx;
}

size_t CountStepsTo(const LobContext& ctx, lob::FeetT target) {
  const double kAngle = lob::RadiansT(lob::MoaT(ctx.zero_angle)).Value();
  lob::TrajectoryStateT s(
      lob::CartesianT<lob::FeetT>(lob::FeetT(0.0)),
      lob::CartesianT<lob::FpsT>(lob::FpsT(ctx.velocity) * std::cos(kAngle),
                                 lob::FpsT(ctx.velocity) * std::sin(kAngle),
                                 lob::FpsT(0.0)));
  lob::spline::CurveView curve(lob::spline::kKnots.data(), &ctx.drags[0]);
  size_t steps = 0;
  // Tolerance absorbs floating point rounding in the integrator (noise is
  // ~1e-13 ft); any real step-size error is at least 1 inch.
  constexpr double kRoundingToleranceFt = 1e-6;
  while (s.P().X() < target - lob::FeetT(kRoundingToleranceFt)) {
    lob::SolveStep(ctx, &s, &curve, target);
    ++steps;
  }
  return steps;
}
struct TwoRangeStates {
  lob::TrajectoryStateT mid;
  lob::TrajectoryStateT end;
};

TwoRangeStates StepToTwoTargets(const LobContext& ctx, double mid_ft,
                                double end_ft) {
  const double kAngle = lob::RadiansT(lob::MoaT(ctx.zero_angle)).Value();
  lob::TrajectoryStateT state(
      lob::CartesianT<lob::FeetT>(lob::FeetT(0.0)),
      lob::CartesianT<lob::FpsT>(lob::FpsT(ctx.velocity) * std::cos(kAngle),
                                 lob::FpsT(ctx.velocity) * std::sin(kAngle),
                                 lob::FpsT(0.0)));
  lob::TrajectoryStepper stepper(ctx, lob::DensityMode::kFixed);
  lob::TrajectoryStateT prev = state;
  while (state.P().X() < lob::FeetT(mid_ft)) {
    prev = state;
    stepper.Step(&state);
  }
  const lob::TrajectoryStateT kAtMid =
      stepper.InterpolateAt(prev, state, lob::FeetT(mid_ft));
  while (state.P().X() < lob::FeetT(end_ft)) {
    prev = state;
    stepper.Step(&state);
  }
  const lob::TrajectoryStateT kAtEnd =
      stepper.InterpolateAt(prev, state, lob::FeetT(end_ft));
  return {kAtMid, kAtEnd};
}

LobContext BuildHeadwindContext(double bc) {
  constexpr uint16_t kLowVelocityFps = 600U;
  constexpr double kHeadwindMph = 100.0;
  constexpr double kHeadwindDeg = 180.0;
  LobBuilder builder{};
  LobBuilderInit(&builder);
  LobBuilderBallisticCoefficientPsi(&builder, bc);
  LobBuilderInitialVelocityFps(&builder, kLowVelocityFps);
  LobBuilderZeroAngleMOA(&builder, kTestZeroAngle);
  LobBuilderWindSpeedMph(&builder, kHeadwindMph);
  LobBuilderWindHeadingDeg(&builder, kHeadwindDeg);
  LobContext ctx{};
  LobBuilderBuild(&builder, &ctx);
  EXPECT_EQ(ctx.error, kLobErrorNone);
  LobBuilderDestroy(&builder);
  return ctx;
}

void ExpectZeroVelocity(const lob::TrajectoryStateT& state) {
  EXPECT_DOUBLE_EQ(state.V().X().Value(), 0.0);
  EXPECT_DOUBLE_EQ(state.V().Y().Value(), 0.0);
  EXPECT_DOUBLE_EQ(state.V().Z().Value(), 0.0);
}
}  // namespace

TEST(SolveStepELRTests, TwelveInchStepOneYardSolveTakesThreeSteps) {
  const LobContext kCtx = BuildContext(12U);
  const lob::FeetT kTarget = lob::YardT(1);

  EXPECT_EQ(CountStepsTo(kCtx, kTarget), 3U);
}

TEST(SolveStepELRTests, OneHundredEightyInchStepTenYardSolveTakesTwoSteps) {
  const LobContext kCtx = BuildContext(180U);
  const lob::FeetT kTarget = lob::FeetT(lob::YardT(10));

  EXPECT_EQ(CountStepsTo(kCtx, kTarget), 2U);
}

TEST(SolveStepELRTests, ComputeStepTargetBehindReturnsStepSize) {
  const LobContext kCtx = BuildContext(36U);  // 1 yard step
  const double kAngle = lob::RadiansT(lob::MoaT(kCtx.zero_angle)).Value();
  lob::TrajectoryStateT s(
      lob::CartesianT<lob::FeetT>(lob::FeetT(100.0)),
      lob::CartesianT<lob::FpsT>(lob::FpsT(kCtx.velocity) * std::cos(kAngle),
                                 lob::FpsT(kCtx.velocity) * std::sin(kAngle),
                                 lob::FpsT(0.0)));
  lob::spline::CurveView curve(lob::spline::kKnots.data(), &kCtx.drags[0]);
  const lob::FeetT kTargetBehind = lob::FeetT(50.0);  // behind s.P().X()=100
  const lob::FeetT kBeforeX = s.P().X();
  lob::SolveStep(kCtx, &s, &curve, kTargetBehind);
  EXPECT_GT(s.P().X().Value(), kBeforeX.Value());

  lob::TrajectoryStateT s2(
      lob::CartesianT<lob::FeetT>(lob::FeetT(100.0)),
      lob::CartesianT<lob::FpsT>(lob::FpsT(kCtx.velocity) * std::cos(kAngle),
                                 lob::FpsT(kCtx.velocity) * std::sin(kAngle),
                                 lob::FpsT(0.0)));
  const lob::FeetT kBeforeX2 = s2.P().X();
  lob::SolveStepELR(kCtx, &s2, &curve, kTargetBehind);
  EXPECT_GT(s2.P().X().Value(), kBeforeX2.Value());
}

TEST(SolveStepELRTests, SolveStepClampsNegativeVx) {
  constexpr uint16_t kLowVelocityFps = 600U;
  constexpr double kHeadwindMph = 100.0;
  constexpr double kHeadwindDeg = 180.0;
  constexpr double kFarTargetFt = 1000.0;
  LobBuilder builder{};
  LobBuilderInit(&builder);
  LobBuilderBallisticCoefficientPsi(&builder, kTestBC);
  LobBuilderInitialVelocityFps(&builder, kLowVelocityFps);
  LobBuilderZeroAngleMOA(&builder, kTestZeroAngle);
  LobBuilderWindSpeedMph(&builder, kHeadwindMph);
  LobBuilderWindHeadingDeg(&builder, kHeadwindDeg);
  LobContext ctx{};
  LobBuilderBuild(&builder, &ctx);
  ASSERT_EQ(ctx.error, kLobErrorNone);
  LobBuilderDestroy(&builder);

  lob::TrajectoryStateT s(lob::CartesianT<lob::FeetT>(lob::FeetT(0.0)),
                          lob::CartesianT<lob::FpsT>(
                              lob::FpsT(1.0), lob::FpsT(0.0), lob::FpsT(0.0)));
  lob::spline::CurveView curve(lob::spline::kKnots.data(), &ctx.drags[0]);
  lob::SolveStep(ctx, &s, &curve, lob::FeetT(kFarTargetFt));
  EXPECT_EQ(s.V().X().Value(), 0.0);
  EXPECT_EQ(s.V().Y().Value(), 0.0);
  EXPECT_EQ(s.V().Z().Value(), 0.0);
}

TEST(SolveStepELRTests, SolveStepELRClampsNegativeVx) {
  constexpr uint16_t kLowVelocityFps = 600U;
  constexpr double kHeadwindMph = 100.0;
  constexpr double kHeadwindDeg = 180.0;
  constexpr double kFarTargetFt = 1000.0;
  LobBuilder builder{};
  LobBuilderInit(&builder);
  LobBuilderBallisticCoefficientPsi(&builder, kTestBC);
  LobBuilderInitialVelocityFps(&builder, kLowVelocityFps);
  LobBuilderZeroAngleMOA(&builder, kTestZeroAngle);
  LobBuilderWindSpeedMph(&builder, kHeadwindMph);
  LobBuilderWindHeadingDeg(&builder, kHeadwindDeg);
  LobContext ctx{};
  LobBuilderBuild(&builder, &ctx);
  ASSERT_EQ(ctx.error, kLobErrorNone);
  LobBuilderDestroy(&builder);

  lob::TrajectoryStateT s(lob::CartesianT<lob::FeetT>(lob::FeetT(0.0)),
                          lob::CartesianT<lob::FpsT>(
                              lob::FpsT(1.0), lob::FpsT(0.0), lob::FpsT(0.0)));
  lob::spline::CurveView curve(lob::spline::kKnots.data(), &ctx.drags[0]);
  lob::SolveStepELR(ctx, &s, &curve, lob::FeetT(kFarTargetFt));
  EXPECT_EQ(s.V().X().Value(), 0.0);
  EXPECT_EQ(s.V().Y().Value(), 0.0);
  EXPECT_EQ(s.V().Z().Value(), 0.0);
}

TEST(TrajectoryStepperTests, HermiteDenseOutputMatchesFineGridAndReusesCache) {
  constexpr uint16_t kFineStepIn = 12U;
  constexpr uint16_t kCoarseStepIn = 180U;  // 15 ft
  constexpr double kMidTargetFt = 22.0;     // falls mid-step in [15, 30] ft
  constexpr double kEndTargetFt = 60.0;     // verifies cached endpoint reuse
  constexpr double kPosTolFt = 1e-4;
  constexpr double kVelTolFps = 1e-2;
  constexpr double kTofTolSec = 1e-6;

  const TwoRangeStates kFine =
      StepToTwoTargets(BuildContext(kFineStepIn), kMidTargetFt, kEndTargetFt);
  const TwoRangeStates kCoarse =
      StepToTwoTargets(BuildContext(kCoarseStepIn), kMidTargetFt, kEndTargetFt);

  EXPECT_NEAR(kCoarse.mid.P().X().Value(), kMidTargetFt, kPosTolFt);
  EXPECT_NEAR(kCoarse.mid.P().Y().Value(), kFine.mid.P().Y().Value(),
              kPosTolFt);
  EXPECT_NEAR(kCoarse.mid.V().X().Value(), kFine.mid.V().X().Value(),
              kVelTolFps);
  EXPECT_NEAR(kCoarse.mid.TOF().Value(), kFine.mid.TOF().Value(), kTofTolSec);

  EXPECT_NEAR(kCoarse.end.P().X().Value(), kEndTargetFt, kPosTolFt);
  EXPECT_NEAR(kCoarse.end.P().Y().Value(), kFine.end.P().Y().Value(),
              kPosTolFt);
  EXPECT_NEAR(kCoarse.end.V().X().Value(), kFine.end.V().X().Value(),
              kVelTolFps);
  EXPECT_NEAR(kCoarse.end.TOF().Value(), kFine.end.TOF().Value(), kTofTolSec);
}

TEST(TrajectoryStepperTests, ClampsNegativeVxInLapseMode) {
  constexpr uint16_t kLowVelocityFps = 600U;
  constexpr double kHeadwindMph = 100.0;
  constexpr double kHeadwindDeg = 180.0;
  LobBuilder builder{};
  LobBuilderInit(&builder);
  LobBuilderBallisticCoefficientPsi(&builder, kTestBC);
  LobBuilderInitialVelocityFps(&builder, kLowVelocityFps);
  LobBuilderZeroAngleMOA(&builder, kTestZeroAngle);
  LobBuilderWindSpeedMph(&builder, kHeadwindMph);
  LobBuilderWindHeadingDeg(&builder, kHeadwindDeg);
  LobContext ctx{};
  LobBuilderBuild(&builder, &ctx);
  ASSERT_EQ(ctx.error, kLobErrorNone);
  LobBuilderDestroy(&builder);

  lob::TrajectoryStateT s(lob::CartesianT<lob::FeetT>(lob::FeetT(0.0)),
                          lob::CartesianT<lob::FpsT>(
                              lob::FpsT(1.0), lob::FpsT(0.0), lob::FpsT(0.0)));
  lob::TrajectoryStepper stepper(ctx, lob::DensityMode::kLapse);
  stepper.Step(&s);
  EXPECT_EQ(s.V().X().Value(), 0.0);
  EXPECT_EQ(s.V().Y().Value(), 0.0);
  EXPECT_EQ(s.V().Z().Value(), 0.0);
}

TEST(TrajectoryStepperTests, ZeroInitialVxRemainsStalled) {
  constexpr uint16_t kOneYardStepIn = 36U;
  const LobContext kCtx = BuildContext(kOneYardStepIn);
  lob::TrajectoryStateT s(lob::CartesianT<lob::FeetT>(lob::FeetT(0.0)),
                          lob::CartesianT<lob::FpsT>(lob::FpsT(0.0)));
  lob::TrajectoryStepper stepper(kCtx, lob::DensityMode::kFixed);
  stepper.Step(&s);
  EXPECT_EQ(s.P().X().Value(), 0.0);
  EXPECT_EQ(s.V().X().Value(), 0.0);
  EXPECT_EQ(s.V().Y().Value(), 0.0);
  EXPECT_EQ(s.V().Z().Value(), 0.0);
}

TEST(TrajectoryStepperTests, SteadyStateStallClampsAndRemainsStalled) {
  constexpr double kLowBC = 0.05;
  constexpr double kInitialVxFps = 20.0;
  constexpr double kHalf = 0.5;
  constexpr size_t kMinSteadySteps = 3U;
  constexpr size_t kMaxSteps = 64U;
  const LobContext kCtx = BuildHeadwindContext(kLowBC);

  lob::TrajectoryStateT s(
      lob::CartesianT<lob::FeetT>(lob::FeetT(0.0)),
      lob::CartesianT<lob::FpsT>(lob::FpsT(kInitialVxFps), lob::FpsT(0.0),
                                 lob::FpsT(0.0)));
  lob::TrajectoryStepper stepper(kCtx, lob::DensityMode::kFixed);
  lob::TrajectoryStateT prev = s;
  size_t steps = 0U;
  while (s.V().X() > lob::FpsT(0.0) && steps < kMaxSteps) {
    prev = s;
    stepper.Step(&s);
    ++steps;
  }
  ASSERT_GE(steps, kMinSteadySteps);
  ExpectZeroVelocity(s);

  const double kMidX = kHalf * (prev.P().X().Value() + s.P().X().Value());
  const lob::TrajectoryStateT kMid =
      stepper.InterpolateAt(prev, s, lob::FeetT(kMidX));
  EXPECT_DOUBLE_EQ(kMid.P().X().Value(), kMidX);

  const double kStallX = s.P().X().Value();
  const double kStallTof = s.TOF().Value();
  stepper.Step(&s);
  EXPECT_DOUBLE_EQ(s.P().X().Value(), kStallX);
  EXPECT_DOUBLE_EQ(s.TOF().Value(), kStallTof);
  ExpectZeroVelocity(s);
}

TEST(TrajectoryStepperTests, InterpolateAtClampsOutOfRangeX) {
  constexpr uint16_t kOneYardStepIn = 36U;
  constexpr double kBelowXFt = -5.0;
  constexpr double kAboveXFt = 10.0;
  const LobContext kCtx = BuildContext(kOneYardStepIn);
  const double kAngle = lob::RadiansT(lob::MoaT(kCtx.zero_angle)).Value();
  lob::TrajectoryStateT s(
      lob::CartesianT<lob::FeetT>(lob::FeetT(0.0)),
      lob::CartesianT<lob::FpsT>(lob::FpsT(kCtx.velocity) * std::cos(kAngle),
                                 lob::FpsT(kCtx.velocity) * std::sin(kAngle),
                                 lob::FpsT(0.0)));
  lob::TrajectoryStepper stepper(kCtx, lob::DensityMode::kFixed);
  const lob::TrajectoryStateT kPrev = s;
  stepper.Step(&s);
  const lob::TrajectoryStateT kBelow =
      stepper.InterpolateAt(kPrev, s, lob::FeetT(kBelowXFt));
  const lob::TrajectoryStateT kAbove =
      stepper.InterpolateAt(kPrev, s, lob::FeetT(kAboveXFt));
  EXPECT_DOUBLE_EQ(kBelow.P().X().Value(), kPrev.P().X().Value());
  EXPECT_DOUBLE_EQ(kBelow.P().Y().Value(), kPrev.P().Y().Value());
  EXPECT_DOUBLE_EQ(kAbove.P().X().Value(), s.P().X().Value());
  EXPECT_DOUBLE_EQ(kAbove.P().Y().Value(), s.P().Y().Value());
}

TEST(TrajectoryStepperTests, StepToTargetNonPositiveSpanIsNoOp) {
  constexpr uint16_t kOneYardStepIn = 36U;
  const LobContext kCtx = BuildContext(kOneYardStepIn);
  const double kAngle = lob::RadiansT(lob::MoaT(kCtx.zero_angle)).Value();
  lob::TrajectoryStateT s(
      lob::CartesianT<lob::FeetT>(lob::FeetT(0.0)),
      lob::CartesianT<lob::FpsT>(lob::FpsT(kCtx.velocity) * std::cos(kAngle),
                                 lob::FpsT(kCtx.velocity) * std::sin(kAngle),
                                 lob::FpsT(0.0)));
  lob::TrajectoryStepper stepper(kCtx, lob::DensityMode::kFixed);
  stepper.Step(&s);
  const double kBeforeX = s.P().X().Value();
  EXPECT_TRUE(stepper.StepToTarget(&s, lob::FeetT(kBeforeX)));
  EXPECT_DOUBLE_EQ(s.P().X().Value(), kBeforeX);
}

TEST(TrajectoryStepperTests, StepAndStepRK4StallCleanlyOnNaNVelocity) {
  constexpr uint16_t kOneYardStepIn = 36U;
  constexpr double kLaunchFps = 2800.0;
  LobContext ctx = BuildContext(kOneYardStepIn);
  const double kNaN = std::numeric_limits<double>::quiet_NaN();
  lob::TrajectoryStepper stepper(ctx, lob::DensityMode::kFixed);
  lob::TrajectoryStateT nan_state(
      lob::CartesianT<lob::FeetT>(lob::FeetT(0.0)),
      lob::CartesianT<lob::FpsT>(lob::FpsT(kNaN), lob::FpsT(0.0),
                                 lob::FpsT(0.0)));
  stepper.Step(&nan_state);
  EXPECT_DOUBLE_EQ(nan_state.V().X().Value(), 0.0);

  // Also drive AB3 past startup into a NaN drag_coeff step
  lob::TrajectoryStateT ab_state(
      lob::CartesianT<lob::FeetT>(lob::FeetT(0.0)),
      lob::CartesianT<lob::FpsT>(lob::FpsT(kLaunchFps), lob::FpsT(0.0),
                                 lob::FpsT(0.0)));
  lob::TrajectoryStepper stepper2(ctx, lob::DensityMode::kFixed);
  stepper2.Step(&ab_state);
  stepper2.Step(&ab_state);
  ctx.drag_coeff = kNaN;
  stepper2.Step(&ab_state);
  EXPECT_DOUBLE_EQ(ab_state.V().X().Value(), 0.0);
}

TEST(TrajectoryStepperTests, MonotoneTimeOfFlightGuardsHandleEdgeCases) {
  constexpr uint16_t kOneYardStepIn = 36U;
  constexpr double kFastFps = 2800.0;
  constexpr double kSlowFps = 10.0;
  constexpr double kMidXFt = 1.5;
  const LobContext kCtx = BuildContext(kOneYardStepIn);

  // Branch 1: InterpolateAt when s_curr.TOF() <= s_prev.TOF() returns y0
  {
    lob::TrajectoryStateT state(
        lob::CartesianT<lob::FeetT>(lob::FeetT(0.0)),
        lob::CartesianT<lob::FpsT>(lob::FpsT(kFastFps), lob::FpsT(0.0),
                                   lob::FpsT(0.0)));
    lob::TrajectoryStepper stepper(kCtx, lob::DensityMode::kFixed);
    const lob::TrajectoryStateT kPrev = state;
    stepper.Step(&state);
    state.TOF(kPrev.TOF());
    const lob::TrajectoryStateT kMid =
        stepper.InterpolateAt(kPrev, state, lob::FeetT(kMidXFt));
    EXPECT_DOUBLE_EQ(kMid.TOF().Value(), kPrev.TOF().Value());
  }

  // Branch 2: AB3 Step clamps negative delta_tof back to forward Euler
  {
    lob::TrajectoryStateT state(
        lob::CartesianT<lob::FeetT>(lob::FeetT(0.0)),
        lob::CartesianT<lob::FpsT>(lob::FpsT(kFastFps), lob::FpsT(0.0),
                                   lob::FpsT(0.0)));
    lob::TrajectoryStepper stepper(kCtx, lob::DensityMode::kFixed);
    stepper.Step(&state);  // hist0_ recorded at 2800 fps
    state.V(lob::FpsT(kSlowFps));
    stepper.Step(&state);  // hist1_ recorded at 10 fps (d1.dtof = 0.1 s/ft)
    const double kTofBefore = state.TOF().Value();
    state.V(lob::FpsT(kFastFps));
    stepper.Step(&state);  // AB3 delta_tof < 0 triggers Euler fallback
    EXPECT_GT(state.TOF().Value(), kTofBefore);
  }
}

TEST(TrajectoryStepperTests, RK4CombinedUpdateStallClampsWithoutStageStall) {
  constexpr double kLowBC = 0.05;
  constexpr double kBoundaryVxFps = 11.5;
  constexpr double kFullStepFt = 3.0;
  const LobContext kCtx = BuildHeadwindContext(kLowBC);

  lob::TrajectoryStateT s(
      lob::CartesianT<lob::FeetT>(lob::FeetT(0.0)),
      lob::CartesianT<lob::FpsT>(lob::FpsT(kBoundaryVxFps), lob::FpsT(0.0),
                                 lob::FpsT(0.0)));
  lob::TrajectoryStepper stepper(kCtx, lob::DensityMode::kFixed);
  stepper.Step(&s);

  // Position reaches the full 3 ft step because every intermediate RK4 stage
  // remained positive, while the combined RK4 velocity update crosses <= 0.
  EXPECT_DOUBLE_EQ(s.P().X().Value(), kFullStepFt);
  ExpectZeroVelocity(s);
}

TEST(TrajectoryStepperTests, StepToTargetLapseAfterTwoStepsUsesSubsteps) {
  constexpr uint16_t kOneYardStepIn = 36U;
  constexpr uint16_t kQuarterFootStepIn = 3U;
  constexpr double kRecoverySpanFt = 7.5;
  constexpr double kPosTolFt = 1e-6;
  constexpr double kDropTolFt = 1e-4;
  constexpr double kVelTolFps = 1e-2;
  const LobContext kCtx = BuildContext(kOneYardStepIn);
  const double kAngle = lob::RadiansT(lob::MoaT(kCtx.zero_angle)).Value();
  lob::TrajectoryStateT s(
      lob::CartesianT<lob::FeetT>(lob::FeetT(0.0)),
      lob::CartesianT<lob::FpsT>(lob::FpsT(kCtx.velocity) * std::cos(kAngle),
                                 lob::FpsT(kCtx.velocity) * std::sin(kAngle),
                                 lob::FpsT(0.0)));
  lob::TrajectoryStepper stepper(kCtx, lob::DensityMode::kLapse);
  stepper.Step(&s);
  stepper.Step(&s);

  const double kTargetFt = s.P().X().Value() + kRecoverySpanFt;
  ASSERT_TRUE(stepper.StepToTarget(&s, lob::FeetT(kTargetFt)));
  EXPECT_NEAR(s.P().X().Value(), kTargetFt, kPosTolFt);

  const LobContext kFineCtx = BuildContext(kQuarterFootStepIn);
  lob::TrajectoryStateT fine(
      lob::CartesianT<lob::FeetT>(lob::FeetT(0.0)),
      lob::CartesianT<lob::FpsT>(
          lob::FpsT(kFineCtx.velocity) * std::cos(kAngle),
          lob::FpsT(kFineCtx.velocity) * std::sin(kAngle), lob::FpsT(0.0)));
  lob::TrajectoryStepper fine_stepper(kFineCtx, lob::DensityMode::kLapse);
  while (fine.P().X() < lob::FeetT(kTargetFt) - lob::FeetT(kPosTolFt)) {
    fine_stepper.Step(&fine);
  }
  EXPECT_NEAR(s.P().Y().Value(), fine.P().Y().Value(), kDropTolFt);
  EXPECT_NEAR(s.V().X().Value(), fine.V().X().Value(), kVelTolFps);
}

TEST(TrajectoryStepperTests, InterpolateAtZeroSpanReturnsCurrState) {
  constexpr uint16_t kOneYardStepIn = 36U;
  const LobContext kCtx = BuildContext(kOneYardStepIn);
  const double kAngle = lob::RadiansT(lob::MoaT(kCtx.zero_angle)).Value();
  lob::TrajectoryStateT s(
      lob::CartesianT<lob::FeetT>(lob::FeetT(0.0)),
      lob::CartesianT<lob::FpsT>(lob::FpsT(kCtx.velocity) * std::cos(kAngle),
                                 lob::FpsT(kCtx.velocity) * std::sin(kAngle),
                                 lob::FpsT(0.0)));
  lob::TrajectoryStepper stepper(kCtx, lob::DensityMode::kFixed);
  stepper.Step(&s);

  const lob::TrajectoryStateT kZeroSpan =
      stepper.InterpolateAt(s, s, s.P().X());
  EXPECT_DOUBLE_EQ(kZeroSpan.P().X().Value(), s.P().X().Value());
  EXPECT_DOUBLE_EQ(kZeroSpan.P().Y().Value(), s.P().Y().Value());
  EXPECT_DOUBLE_EQ(kZeroSpan.V().X().Value(), s.V().X().Value());
  EXPECT_DOUBLE_EQ(kZeroSpan.TOF().Value(), s.TOF().Value());
}

TEST(TrajectoryStepperTests, InFlightCassinisAppliesToElrOnlyAndClamps) {
  constexpr double kBc = 0.5;
  constexpr double kInitialVelocityFps = 2800.0;
  constexpr double kZeroAngleMoa = 5.0;
  constexpr double kLatDeg = 45.0;
  constexpr double kAltFt = 5000.0;
  constexpr double kDeltaHeightFt = 1000.0;
  constexpr double kProbeSpeedFps = 2000.0;
  constexpr double kMinGravityScale = 0.5;

  LobBuilder builder{};
  LobBuilderInit(&builder);
  LobBuilderBallisticCoefficientPsi(&builder, kBc);
  LobBuilderBCDragFunction(&builder, kLobDragFunctionG7);
  LobBuilderInitialVelocityFps(&builder, kInitialVelocityFps);
  LobBuilderZeroAngleMOA(&builder, kZeroAngleMoa);
  LobBuilderLatitudeDeg(&builder, kLatDeg);
  LobBuilderAltitudeOfFiringSiteFt(&builder, kAltFt);
  LobContext ctx{};
  LobBuilderBuild(&builder, &ctx);
  LobBuilderDestroy(&builder);
  ASSERT_EQ(ctx.error, kLobErrorNone);
  ASSERT_GT(ctx.gravity_c1, 0.0);

  LobContext const_ctx = ctx;
  const_ctx.gravity_c1 = 0.0;
  const_ctx.gravity_c2 = 0.0;

  // Fixed-density solver ignores c1/c2 bit-for-bit.
  const std::array<uint32_t, 2> kRanges = {0U, 3000U};
  std::array<LobOutput, 2> flat_var{};
  std::array<LobOutput, 2> flat_const{};
  ASSERT_EQ(LobSolve(&ctx, kRanges.data(), flat_var.data(), 2U), 2U);
  ASSERT_EQ(LobSolve(&const_ctx, kRanges.data(), flat_const.data(), 2U), 2U);
  EXPECT_DOUBLE_EQ(flat_var[1].elevation, flat_const[1].elevation);
  EXPECT_DOUBLE_EQ(flat_var[1].velocity, flat_const[1].velocity);

  // ELR step reflects weaker gravity at +1000 ft and stronger at -1000 ft.
  lob::spline::CurveView curve(lob::spline::kKnots.data(), &ctx.drags[0]);
  lob::TrajectoryStateT up_var(
      lob::CartesianT<lob::FeetT>(lob::FeetT(0.0), lob::FeetT(kDeltaHeightFt),
                                  lob::FeetT(0.0)),
      lob::CartesianT<lob::FpsT>(lob::FpsT(kProbeSpeedFps), lob::FpsT(0.0),
                                 lob::FpsT(0.0)));
  lob::TrajectoryStateT up_const = up_var;
  lob::SolveStepELR(ctx, &up_var, &curve);
  lob::SolveStepELR(const_ctx, &up_const, &curve);
  EXPECT_GT(up_var.V().Y().Value(), up_const.V().Y().Value());

  lob::TrajectoryStateT down_var(
      lob::CartesianT<lob::FeetT>(lob::FeetT(0.0), lob::FeetT(-kDeltaHeightFt),
                                  lob::FeetT(0.0)),
      lob::CartesianT<lob::FpsT>(lob::FpsT(kProbeSpeedFps), lob::FpsT(0.0),
                                 lob::FpsT(0.0)));
  lob::TrajectoryStateT down_const = down_var;
  lob::SolveStepELR(ctx, &down_var, &curve);
  lob::SolveStepELR(const_ctx, &down_const, &curve);
  EXPECT_LT(down_var.V().Y().Value(), down_const.V().Y().Value());

  // Extreme scale clamps to kMinGravityScale (0.5).
  LobContext clamped_ctx = ctx;
  clamped_ctx.gravity_c1 = 1.0;
  clamped_ctx.gravity_c2 = 0.0;
  lob::TrajectoryStateT huge(
      lob::CartesianT<lob::FeetT>(lob::FeetT(0.0), lob::FeetT(100.0),
                                  lob::FeetT(0.0)),
      lob::CartesianT<lob::FpsT>(lob::FpsT(kProbeSpeedFps), lob::FpsT(0.0),
                                 lob::FpsT(0.0)));
  lob::SolveStepELR(clamped_ctx, &huge, &curve);
  EXPECT_TRUE(std::isfinite(huge.V().Y().Value()));
  EXPECT_LT(huge.V().Y().Value(), 0.0);
  LobContext half_ctx = const_ctx;
  half_ctx.gravity.x *= kMinGravityScale;
  half_ctx.gravity.y *= kMinGravityScale;
  lob::TrajectoryStateT ref_half(
      lob::CartesianT<lob::FeetT>(lob::FeetT(0.0), lob::FeetT(100.0),
                                  lob::FeetT(0.0)),
      lob::CartesianT<lob::FpsT>(lob::FpsT(kProbeSpeedFps), lob::FpsT(0.0),
                                 lob::FpsT(0.0)));
  lob::SolveStepELR(half_ctx, &ref_half, &curve);
  EXPECT_NEAR(huge.V().Y().Value(), ref_half.V().Y().Value(), 1e-6);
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
