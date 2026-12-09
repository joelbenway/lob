// Copyright (c) 2025  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

#include "ode.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <memory>
#include <utility>

#include "cartesian.hpp"
#include "eng_units.hpp"

namespace tests {

TEST(OdeTests, EulerStep) {
  const double kY0 = 1.0;
  const double kT0 = 0.0;
  const double kTFinal = 5.0;
  const double kDT = 0.001;

  // This is ordinary differential equation to solve
  auto ode = [](double t, double y) { return std::pow(std::sin(t), 2) * y; };

  // The solved ode will provide an expected solution
  auto y_exact = [](double t_0, double y_0, double t) {
    auto exponent = ((t - t_0) - (std::sin(t) * std::cos(t) -
                                  std::sin(t_0) * std::cos(t_0))) /
                    2;
    return y_0 * std::exp(exponent);
  };

  double y = kY0;
  double t = kT0;
  const double kError = 0.1;
  while (t < kTFinal) {
    y = lob::EulerStep(t, y, kDT, ode);
    t += kDT;
    const double kExpectedSolution = y_exact(kT0, kY0, t);
    EXPECT_NEAR(y, kExpectedSolution, kError);
  }
}

TEST(OdeTests, HeunStep) {
  const double kY0 = 1.0;
  const double kT0 = 0.0;
  const double kTFinal = 5.0;
  const double kDT = 0.1;

  // This is ordinary differential equation to solve
  auto ode = [](double t, double y) { return std::pow(std::sin(t), 2) * y; };

  // The solved ode will provide an expected solution
  auto y_exact = [](double t_0, double y_0, double t) {
    auto exponent = ((t - t_0) - (std::sin(t) * std::cos(t) -
                                  std::sin(t_0) * std::cos(t_0))) /
                    2;
    return y_0 * std::exp(exponent);
  };

  double y = kY0;
  double t = kT0;
  const double kError = 0.1;
  while (t < kTFinal) {
    y = lob::HeunStep(t, y, kDT, ode);
    t += kDT;
    const double kExpectedSolution = y_exact(kT0, kY0, t);
    EXPECT_NEAR(y, kExpectedSolution, kError);
  }
}

TEST(OdeTests, RungeKuttaStep) {
  const double kY0 = 1.0;
  const double kT0 = 0.0;
  const double kTFinal = 5.0;
  const double kDT = 0.5;

  // This is ordinary differential equation to solve
  auto ode = [](double t, double y) { return std::pow(std::sin(t), 2) * y; };

  // The solved ode will provide an expected solution
  auto y_exact = [](double t_0, double y_0, double t) {
    auto exponent = ((t - t_0) - (std::sin(t) * std::cos(t) -
                                  std::sin(t_0) * std::cos(t_0))) /
                    2;
    return y_0 * std::exp(exponent);
  };

  double y = kY0;
  double t = kT0;
  const double kError = 0.1;
  while (t < kTFinal) {
    y = lob::RungeKuttaStep(t, y, kDT, ode);
    t += kDT;
    const double kExpectedSolution = y_exact(kT0, kY0, t);
    EXPECT_NEAR(y, kExpectedSolution, kError);
  }
}

TEST(OdeTests, Abm2PecStepAccuracyAndEvalCount) {
  constexpr double kY0 = 1.0;
  constexpr double kT0 = 0.0;
  constexpr double kDT = 0.1;
  constexpr size_t kSteps = 50U;
  constexpr double kError = 0.1;

  size_t eval_count = 0U;
  auto ode = [&](double t, double y) {
    ++eval_count;
    const double kSinT = std::sin(t);
    return kSinT * kSinT * y;
  };

  auto y_exact = [](double t_0, double y_0, double t) {
    constexpr double kHalf = 0.5;
    const double kExponent = ((t - t_0) - ((std::sin(t) * std::cos(t)) -
                                           (std::sin(t_0) * std::cos(t_0)))) *
                             kHalf;
    return y_0 * std::exp(kExponent);
  };

  double f_prev = 0.0;
  double f_curr = 0.0;
  double t = kT0;
  double y = lob::Abm2PecStart(t, kY0, kDT, ode, &f_prev, &f_curr);
  t += kDT;
  EXPECT_EQ(eval_count, 2U);
  EXPECT_NEAR(y, y_exact(kT0, kY0, t), kError);

  for (size_t i = 1U; i < kSteps; ++i) {
    y = lob::Abm2PecStep(t, y, kDT, ode, &f_prev, &f_curr);
    t += kDT;
    EXPECT_NEAR(y, y_exact(kT0, kY0, t), kError);
  }

  // Startup uses 2 RHS evals; every subsequent step uses exactly 1 RHS eval.
  EXPECT_EQ(eval_count, kSteps + 1U);
}

TEST(OdeTests, Abm2PecSecondOrderConvergence) {
  constexpr double kY0 = 1.0;
  constexpr double kT0 = 0.0;
  constexpr double kTFinal = 2.0;
  constexpr size_t kCoarseSteps = 40U;
  constexpr size_t kFineSteps = 80U;
  constexpr double kExpectedRatioMin = 3.5;

  auto ode = [](double t, double y) {
    const double kSinT = std::sin(t);
    return kSinT * kSinT * y;
  };
  constexpr double kHalf = 0.5;
  const double kExact =
      kY0 *
      std::exp((kTFinal - (std::sin(kTFinal) * std::cos(kTFinal))) * kHalf);

  auto run = [&](size_t steps) {
    const double kDt = kTFinal / static_cast<double>(steps);
    double f_prev = 0.0;
    double f_curr = 0.0;
    double t = kT0;
    double y = lob::Abm2PecStart(t, kY0, kDt, ode, &f_prev, &f_curr);
    t += kDt;
    for (size_t i = 1U; i < steps; ++i) {
      y = lob::Abm2PecStep(t, y, kDt, ode, &f_prev, &f_curr);
      t += kDt;
    }
    return std::abs(y - kExact);
  };

  const double kCoarseErr = run(kCoarseSteps);
  const double kFineErr = run(kFineSteps);
  EXPECT_GT(kCoarseErr / kFineErr, kExpectedRatioMin);
}

TEST(OdeTests, Ab3StepAccuracyEvalCountAndThirdOrder) {
  constexpr double kY0 = 1.0;
  constexpr double kT0 = 0.0;
  constexpr double kTFinal = 2.0;
  constexpr size_t kCoarseSteps = 40U;
  constexpr size_t kFineSteps = 80U;
  constexpr double kExpectedRatioMin = 7.0;
  constexpr double kMaxCoarseErr = 1e-3;
  constexpr size_t kStartupEvals = 8U;

  auto ode_fn = [](double t, double y) {
    const double kSinT = std::sin(t);
    return kSinT * kSinT * y;
  };
  constexpr double kHalf = 0.5;
  const double kExact =
      kY0 *
      std::exp((kTFinal - (std::sin(kTFinal) * std::cos(kTFinal))) * kHalf);

  auto run = [&](size_t steps, size_t* pevals) {
    const double kDt = kTFinal / static_cast<double>(steps);
    size_t evals = 0U;
    auto ode = [&](double t, double y) {
      ++evals;
      return ode_fn(t, y);
    };
    double f_prev2 = 0.0;
    double f_prev1 = 0.0;
    double t = kT0;
    double y = lob::Ab3Start(t, kY0, kDt, ode, &f_prev2, &f_prev1);
    t += kDt + kDt;
    for (size_t i = 2U; i < steps; ++i) {
      y = lob::Ab3Step(t, y, kDt, ode, &f_prev2, &f_prev1);
      t += kDt;
    }
    *pevals = evals;
    return std::abs(y - kExact);
  };

  size_t coarse_evals = 0U;
  size_t fine_evals = 0U;
  const double kCoarseErr = run(kCoarseSteps, &coarse_evals);
  const double kFineErr = run(kFineSteps, &fine_evals);
  EXPECT_EQ(coarse_evals, kStartupEvals + (kCoarseSteps - 2U));
  EXPECT_EQ(fine_evals, kStartupEvals + (kFineSteps - 2U));
  EXPECT_LT(kCoarseErr, kMaxCoarseErr);
  EXPECT_GT(kCoarseErr / kFineErr, kExpectedRatioMin);
}

TEST(OdeTests, HermiteInterpolateExactForCubic) {
  // p(x) = 2x^3 - 3x^2 + 4x + 5, p'(x) = 6x^2 - 6x + 4 on [1.0, 4.0]
  constexpr double kA = 2.0;
  constexpr double kB = -3.0;
  constexpr double kC = 4.0;
  constexpr double kD = 5.0;
  constexpr double kThree = 3.0;
  constexpr double kTwo = 2.0;
  constexpr double kX0 = 1.0;
  constexpr double kDt = 3.0;
  constexpr double kX1 = kX0 + kDt;
  constexpr double kTol = 1e-11;

  auto poly = [&](double x) { return (((((kA * x) + kB) * x) + kC) * x) + kD; };
  auto deriv = [&](double x) {
    return ((((kThree * kA) * x) + (kTwo * kB)) * x) + kC;
  };

  const double kY0 = poly(kX0);
  const double kF0 = deriv(kX0);
  const double kY1 = poly(kX1);
  const double kF1 = deriv(kX1);

  constexpr size_t kNumTaus = 5U;
  constexpr double kQuarter = 0.25;
  constexpr double kHalf = 0.5;
  constexpr double kThreeQuarters = 0.75;
  constexpr std::array<double, kNumTaus> kTaus = {0.0, kQuarter, kHalf,
                                                  kThreeQuarters, 1.0};
  for (const double kTau : kTaus) {
    const double kActual =
        lob::HermiteInterpolate(kY0, kF0, kY1, kF1, kDt, kTau);
    const double kExpected = poly(kX0 + (kDt * kTau));
    EXPECT_NEAR(kActual, kExpected, kTol);
  }
}

TEST(OdeTests, HermiteInterpolateTrajectoryState) {
  constexpr double kStepFt = 3.0;
  constexpr double kHalf = 0.5;
  constexpr double kTol = 1e-12;
  constexpr double kVx0 = 1000.0;
  constexpr double kVy0 = 10.0;
  constexpr double kDyDx = 0.5;
  constexpr double kDvxDx = -2.0;
  constexpr double kDvyDx = -0.1;
  constexpr double kDtofDx = 0.001;
  const lob::FeetT kDt(kStepFt);
  const lob::TrajectoryStateT kS0(
      lob::CartesianT<lob::FeetT>(lob::FeetT(0.0), lob::FeetT(1.0),
                                  lob::FeetT(0.0)),
      lob::CartesianT<lob::FpsT>(lob::FpsT(kVx0), lob::FpsT(kVy0),
                                 lob::FpsT(0.0)),
      lob::SecT(0.0));
  const lob::TrajectoryStateT kF(
      lob::CartesianT<lob::FeetT>(lob::FeetT(1.0), lob::FeetT(kDyDx),
                                  lob::FeetT(0.0)),
      lob::CartesianT<lob::FpsT>(lob::FpsT(kDvxDx), lob::FpsT(kDvyDx),
                                 lob::FpsT(0.0)),
      lob::SecT(kDtofDx));
  const lob::TrajectoryStateT kS1 = kS0 + (kF * kDt);
  const lob::TrajectoryStateT kMid =
      lob::HermiteInterpolate(kS0, kF, kS1, kF, kDt, kHalf);
  const lob::TrajectoryStateT kExpected = kS0 + (kF * (kDt * kHalf));
  EXPECT_NEAR(kMid.P().X().Value(), kExpected.P().X().Value(), kTol);
  EXPECT_NEAR(kMid.P().Y().Value(), kExpected.P().Y().Value(), kTol);
  EXPECT_NEAR(kMid.V().X().Value(), kExpected.V().X().Value(), kTol);
  EXPECT_NEAR(kMid.TOF().Value(), kExpected.TOF().Value(), kTol);
}

TEST(OdeTests, TrajectoryStateTConstrutor) {
  const auto kP =
      lob::CartesianT<lob::FeetT>(lob::FeetT(3), lob::FeetT(4), lob::FeetT(0));
  const auto kV =
      lob::CartesianT<lob::FpsT>(lob::FpsT(3), lob::FpsT(4), lob::FpsT(0));
  std::unique_ptr<lob::TrajectoryStateT> pa = nullptr;
  std::unique_ptr<lob::TrajectoryStateT> pb = nullptr;
  pa = std::make_unique<lob::TrajectoryStateT>();
  pb = std::make_unique<lob::TrajectoryStateT>(kP, kV);
  ASSERT_NE(pa.get(), nullptr);
  ASSERT_NE(pb.get(), nullptr);
  pa.reset();
  pb.reset();
}

TEST(OdeTests, TrajectoryStateTMoveConstructor) {
  const auto kP =
      lob::CartesianT<lob::FeetT>(lob::FeetT(3), lob::FeetT(4), lob::FeetT(0));
  const auto kV =
      lob::CartesianT<lob::FpsT>(lob::FpsT(3), lob::FpsT(4), lob::FpsT(0));
  lob::TrajectoryStateT a(kP, kV);
  const lob::TrajectoryStateT kB(std::move(a));
  EXPECT_DOUBLE_EQ(kB.P().Magnitude().Value(), 5.0);
  EXPECT_DOUBLE_EQ(kB.V().Magnitude().Value(), 5.0);
}

TEST(OdeTests, TrajectoryStateTCopyAssignment) {
  const auto kP1 =
      lob::CartesianT<lob::FeetT>(lob::FeetT(3), lob::FeetT(4), lob::FeetT(0));
  const auto kP2 =
      lob::CartesianT<lob::FeetT>(lob::FeetT(5), lob::FeetT(12), lob::FeetT(0));
  const auto kV1 =
      lob::CartesianT<lob::FpsT>(lob::FpsT(3), lob::FpsT(4), lob::FpsT(0));
  const auto kV2 =
      lob::CartesianT<lob::FpsT>(lob::FpsT(5), lob::FpsT(12), lob::FpsT(0));
  lob::TrajectoryStateT a(kP1, kV1);
  const lob::TrajectoryStateT kB(kP2, kV2);
  EXPECT_DOUBLE_EQ(a.P().Magnitude().Value(), 5.0);
  EXPECT_DOUBLE_EQ(a.V().Magnitude().Value(), 5.0);
  EXPECT_DOUBLE_EQ(kB.P().Magnitude().Value(), 13.0);
  EXPECT_DOUBLE_EQ(kB.V().Magnitude().Value(), 13.0);
  a = kB;
  EXPECT_DOUBLE_EQ(a.P().Magnitude().Value(), kB.P().Magnitude().Value());
  EXPECT_DOUBLE_EQ(a.V().Magnitude().Value(), kB.V().Magnitude().Value());
  lob::TrajectoryStateT* pa = &a;
  EXPECT_DOUBLE_EQ(pa->P().Magnitude().Value(), kB.P().Magnitude().Value());
  EXPECT_DOUBLE_EQ(pa->V().Magnitude().Value(), kB.V().Magnitude().Value());
}

TEST(OdeTests, Addition) {
  const auto kP =
      lob::CartesianT<lob::FeetT>(lob::FeetT(3), lob::FeetT(4), lob::FeetT(0));
  const auto kV =
      lob::CartesianT<lob::FpsT>(lob::FpsT(3), lob::FpsT(4), lob::FpsT(0));
  lob::TrajectoryStateT a = lob::TrajectoryStateT(kP, kV);
  lob::TrajectoryStateT b;
  b = b + 1;
  EXPECT_DOUBLE_EQ(b.P().X().Value(), 1.0);
  a = a + b;
  EXPECT_DOUBLE_EQ(a.P().X().Value(), kP.X().Value() + b.P().X().Value());
}

TEST(OdeTests, Subtraction) {
  const auto kP1 =
      lob::CartesianT<lob::FeetT>(lob::FeetT(5), lob::FeetT(5), lob::FeetT(0));
  const auto kP2 =
      lob::CartesianT<lob::FeetT>(lob::FeetT(3), lob::FeetT(4), lob::FeetT(0));
  const auto kV1 =
      lob::CartesianT<lob::FpsT>(lob::FpsT(5), lob::FpsT(5), lob::FpsT(0));
  const auto kV2 =
      lob::CartesianT<lob::FpsT>(lob::FpsT(3), lob::FpsT(4), lob::FpsT(0));
  lob::TrajectoryStateT a(kP1, kV1);
  const lob::TrajectoryStateT kB(kP2, kV2);
  a = a - kB;
  EXPECT_DOUBLE_EQ(a.P().X().Value(), kP1.X().Value() - kP2.X().Value());
  EXPECT_DOUBLE_EQ(a.P().Y().Value(), kP1.Y().Value() - kP2.Y().Value());
  EXPECT_DOUBLE_EQ(a.V().X().Value(), kV1.X().Value() - kV2.X().Value());
  EXPECT_DOUBLE_EQ(a.V().Y().Value(), kV1.Y().Value() - kV2.Y().Value());
}

TEST(OdeTests, Multiplication) {
  const auto kP =
      lob::CartesianT<lob::FeetT>(lob::FeetT(3), lob::FeetT(4), lob::FeetT(0));
  const auto kV =
      lob::CartesianT<lob::FpsT>(lob::FpsT(3), lob::FpsT(4), lob::FpsT(0));
  lob::TrajectoryStateT a = lob::TrajectoryStateT(kP, kV);
  a = a * 2;
  EXPECT_DOUBLE_EQ(a.P().X().Value(), kP.X().Value() * 2);
}

TEST(OdeTests, Input) {
  const double kA = 3.0;
  const double kB = 4.0;
  const auto kP = lob::CartesianT<lob::FeetT>(lob::FeetT(kA), lob::FeetT(kB),
                                              lob::FeetT(0));
  const auto kV =
      lob::CartesianT<lob::FpsT>(lob::FpsT(kA), lob::FpsT(kB), lob::FpsT(0));
  lob::TrajectoryStateT a = lob::TrajectoryStateT(kP, kV);
  lob::TrajectoryStateT b = lob::TrajectoryStateT(kP, kV);
  a.P(lob::FeetT(kB));
  a.V(lob::FpsT(kA));
  b.P(kB);
  b.V(kA);
  EXPECT_DOUBLE_EQ(a.P().X().Value(), kB);
  EXPECT_DOUBLE_EQ(a.V().X().Value(), kA);
  EXPECT_DOUBLE_EQ(b.P().X().Value(), kB);
  EXPECT_DOUBLE_EQ(b.V().X().Value(), kA);
}

TEST(OdeTests, TOFSetter) {
  constexpr double kTof = 2.5;
  lob::TrajectoryStateT s;
  EXPECT_DOUBLE_EQ(s.TOF().Value(), 0.0);
  s.TOF(lob::SecT(kTof));
  EXPECT_DOUBLE_EQ(s.TOF().Value(), kTof);
  s.TOF(lob::SecT(0.0));
  EXPECT_DOUBLE_EQ(s.TOF().Value(), 0.0);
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