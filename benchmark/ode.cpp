// Copyright (c) 2025  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

#include "ode.hpp"

#include <benchmark/benchmark.h>

#include <cmath>
#include <cstddef>

namespace benchmark {
namespace {

// 2D point-mass ballistic state: position (ft) and velocity (fps)
struct Ball2 {
  double x, y, vx, vy;
  Ball2 operator+(const Ball2& r) const {
    return {x + r.x, y + r.y, vx + r.vx, vy + r.vy};
  }
  Ball2 operator*(double s) const { return {x * s, y * s, vx * s, vy * s}; }
};

constexpr double kG = 32.174;
constexpr double kDrag = 1e-3;
constexpr Ball2 kInit{0.0, 0.0, 3000.0, 0.0};
constexpr double kTFinal = 1.0;

auto MakeBallisticOde() {
  return [](double /*t*/, const Ball2& s) -> Ball2 {
    const double kV = std::sqrt((s.vx * s.vx) + (s.vy * s.vy));
    const double kAx = -(kDrag * kV * s.vx);
    const double kAy = -(kG + (kDrag * kV * s.vy));
    return {s.vx, s.vy, kAx, kAy};
  };
}

// Reference: RK4 at dt=1e-5 (100k steps), computed once at startup
Ball2 Reference() {
  constexpr size_t kSteps = 100000U;
  constexpr double kDt = kTFinal / static_cast<double>(kSteps);
  Ball2 y = kInit;
  double t = 0.0;
  for (size_t i = 0; i < kSteps; ++i) {
    auto ode = MakeBallisticOde();
    y = lob::RungeKuttaStep<double, Ball2, decltype(ode)>(t, y, kDt, ode);
    t += kDt;
  }
  return y;
}
const Ball2& Ref() {
  static const Ball2 kRef = Reference();
  return kRef;
}

void EulerStepBM(benchmark::State& state) {
  constexpr double kDt = 1e-4;
  constexpr auto kStep = static_cast<size_t>(kTFinal / kDt);
  for (auto _ : state) {
    auto ode = MakeBallisticOde();
    Ball2 y = kInit;
    double t = 0.0;
    for (size_t i = 0; i < kStep; ++i) {
      y = lob::EulerStep(t, y, kDt, ode);
      t += kDt;
    }
    benchmark::DoNotOptimize(y);
    const auto& ref = Ref();
    const double kErr = std::hypot(y.x - ref.x, y.y - ref.y);
    state.counters["error_ft"] = kErr;
  }
}

void HeunStepBM(benchmark::State& state) {
  constexpr double kDt = 1e-3;
  constexpr auto kStep = static_cast<size_t>(kTFinal / kDt);
  for (auto _ : state) {
    auto ode = MakeBallisticOde();
    Ball2 y = kInit;
    double t = 0.0;
    for (size_t i = 0; i < kStep; ++i) {
      y = lob::HeunStep(t, y, kDt, ode);
      t += kDt;
    }
    benchmark::DoNotOptimize(y);
    const auto& ref = Ref();
    const double kErr = std::hypot(y.x - ref.x, y.y - ref.y);
    state.counters["error_ft"] = kErr;
  }
}

void Abm2PecStepBM(benchmark::State& state) {
  constexpr double kDt = 1e-3;
  constexpr auto kStep = static_cast<size_t>(kTFinal / kDt);
  for (auto _ : state) {
    auto ode = MakeBallisticOde();
    Ball2 f_prev{};
    Ball2 f_curr{};
    double t = 0.0;
    Ball2 y = lob::Abm2PecStart(t, kInit, kDt, ode, &f_prev, &f_curr);
    t += kDt;
    for (size_t i = 1; i < kStep; ++i) {
      y = lob::Abm2PecStep(t, y, kDt, ode, &f_prev, &f_curr);
      t += kDt;
    }
    benchmark::DoNotOptimize(y);
    const auto& ref = Ref();
    const double kErr = std::hypot(y.x - ref.x, y.y - ref.y);
    state.counters["error_ft"] = kErr;
  }
}

void Ab3StepBM(benchmark::State& state) {
  constexpr double kDt = 1e-3;
  constexpr auto kStep = static_cast<size_t>(kTFinal / kDt);
  for (auto _ : state) {
    auto ode = MakeBallisticOde();
    Ball2 f_prev2{};
    Ball2 f_prev1{};
    double t = 0.0;
    Ball2 y = lob::Ab3Start(t, kInit, kDt, ode, &f_prev2, &f_prev1);
    t += kDt + kDt;
    for (size_t i = 2; i < kStep; ++i) {
      y = lob::Ab3Step(t, y, kDt, ode, &f_prev2, &f_prev1);
      t += kDt;
    }
    benchmark::DoNotOptimize(y);
    const auto& ref = Ref();
    const double kErr = std::hypot(y.x - ref.x, y.y - ref.y);
    state.counters["error_ft"] = kErr;
  }
}

void Ab3StepMatchedErrBM(benchmark::State& state) {
  constexpr double kDt = 5e-3;
  constexpr auto kStep = static_cast<size_t>(kTFinal / kDt);
  for (auto _ : state) {
    auto ode = MakeBallisticOde();
    Ball2 f_prev2{};
    Ball2 f_prev1{};
    double t = 0.0;
    Ball2 y = lob::Ab3Start(t, kInit, kDt, ode, &f_prev2, &f_prev1);
    t += kDt + kDt;
    for (size_t i = 2; i < kStep; ++i) {
      y = lob::Ab3Step(t, y, kDt, ode, &f_prev2, &f_prev1);
      t += kDt;
    }
    benchmark::DoNotOptimize(y);
    const auto& ref = Ref();
    const double kErr = std::hypot(y.x - ref.x, y.y - ref.y);
    state.counters["error_ft"] = kErr;
  }
}

void RungeKuttaStepBM(benchmark::State& state) {
  constexpr double kDt = 1e-2;
  constexpr auto kStep = static_cast<size_t>(kTFinal / kDt);
  for (auto _ : state) {
    auto ode = MakeBallisticOde();
    Ball2 y = kInit;
    double t = 0.0;
    for (size_t i = 0; i < kStep; ++i) {
      y = lob::RungeKuttaStep(t, y, kDt, ode);
      t += kDt;
    }
    benchmark::DoNotOptimize(y);
    const auto& ref = Ref();
    const double kErr = std::hypot(y.x - ref.x, y.y - ref.y);
    state.counters["error_ft"] = kErr;
  }
}

}  // namespace

BENCHMARK(EulerStepBM);
BENCHMARK(HeunStepBM);
BENCHMARK(Abm2PecStepBM);
BENCHMARK(Ab3StepBM);
BENCHMARK(Ab3StepMatchedErrBM);
BENCHMARK(RungeKuttaStepBM);

}  // namespace benchmark

BENCHMARK_MAIN();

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
