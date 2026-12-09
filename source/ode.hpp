// Copyright (c) 2025  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

#pragma once

#include <algorithm>
#include <cassert>
#include <utility>

#include "cartesian.hpp"
#include "eng_units.hpp"

namespace lob {

// Generic implementation of Euler's method
template <typename T, typename Y, typename F>
constexpr Y EulerStep(const T& t_i, const Y& y_i, T dt, const F& f) {
  return y_i + (f(t_i, y_i) * dt);
}

// Generic implementation of Heun's method
template <typename T, typename Y, typename F>
constexpr Y HeunStep(const T& t_i, const Y& y_i, T dt, const F& f) {
  const T kQuanta = dt / 2;
  const Y k1 = f(t_i, y_i);
  const Y k2 = f(t_i + dt, y_i + (k1 * dt));
  return y_i + ((k1 + k2) * kQuanta);
}

// Generic implementation of fourth order Runge-Kutta method
template <typename T, typename Y, typename F>
constexpr Y RungeKuttaStep(const T& t_i, const Y& y_i, T dt, const F& f) {
  const T kHalfStep = dt / 2;
  const T kQuanta = dt / 6;
  const T kDouble = static_cast<T>(2);
  const Y k1 = f(t_i, y_i);
  const Y k2 = f(t_i + kHalfStep, y_i + (k1 * kHalfStep));
  const Y k3 = f(t_i + kHalfStep, y_i + (k2 * kHalfStep));
  const Y k4 = f(t_i + dt, y_i + (k3 * dt));
  return y_i + ((k1 + k2 * kDouble + k3 * kDouble + k4) * kQuanta);
}

// Startup step for second-order Adams-Bashforth-Moulton (PEC mode):
// advances y_0 -> y_1 via Heun's method and records derivative history.
template <typename T, typename Y, typename F>
constexpr Y Abm2PecStart(const T& t_0, const Y& y_0, T dt, const F& f,
                         Y* pf_prev, Y* pf_curr) {
  assert(pf_prev != nullptr && pf_curr != nullptr);
  constexpr double kHalf = 0.5;
  const Y kF0 = f(t_0, y_0);
  const Y kYPred = y_0 + (kF0 * dt);
  const Y kF1 = f(t_0 + dt, kYPred);
  *pf_prev = kF0;
  *pf_curr = kF1;
  return y_0 + ((kF0 + kF1) * (dt * kHalf));
}

// Steady-state step for second-order Adams-Bashforth-Moulton (PEC mode):
// 1 RHS evaluation per step using prior derivatives f_{n-1} and f_n.
template <typename T, typename Y, typename F>
constexpr Y Abm2PecStep(const T& t_i, const Y& y_i, T dt, const F& f,
                        Y* pf_prev, Y* pf_curr) {
  assert(pf_prev != nullptr && pf_curr != nullptr);
  constexpr double kPredictCurr = 1.5;
  constexpr double kPredictPrev = -0.5;
  constexpr double kHalf = 0.5;
  const Y kFPrev = *pf_prev;
  const Y kFCurr = *pf_curr;
  const Y kYPred =
      y_i + (((kFCurr * kPredictCurr) + (kFPrev * kPredictPrev)) * dt);
  const Y kFNext = f(t_i + dt, kYPred);
  *pf_prev = kFCurr;
  *pf_curr = kFNext;
  return y_i + ((kFCurr + kFNext) * (dt * kHalf));
}

// Startup for third-order Adams-Bashforth: advances y_0 -> y_2 via two RK4
// steps and records derivative history f_0 = f(t_0, y_0), f_1 = f(t_1, y_1).
template <typename T, typename Y, typename F>
constexpr Y Ab3Start(const T& t_0, const Y& y_0, T dt, const F& f, Y* pf_prev2,
                     Y* pf_prev1) {
  assert(pf_prev2 != nullptr && pf_prev1 != nullptr);
  constexpr double kHalf = 0.5;
  constexpr double kSixth = 1.0 / 6.0;
  constexpr double kTwo = 2.0;
  const T kHalfStep = dt * kHalf;
  const T kQuanta = dt * kSixth;

  const Y kF0 = f(t_0, y_0);
  const Y kA2 = f(t_0 + kHalfStep, y_0 + (kF0 * kHalfStep));
  const Y kA3 = f(t_0 + kHalfStep, y_0 + (kA2 * kHalfStep));
  const Y kA4 = f(t_0 + dt, y_0 + (kA3 * dt));
  const Y kY1 = y_0 + ((((kF0 + (kA2 * kTwo)) + (kA3 * kTwo)) + kA4) * kQuanta);

  const T kT1 = t_0 + dt;
  const Y kF1 = f(kT1, kY1);
  const Y kB2 = f(kT1 + kHalfStep, kY1 + (kF1 * kHalfStep));
  const Y kB3 = f(kT1 + kHalfStep, kY1 + (kB2 * kHalfStep));
  const Y kB4 = f(kT1 + dt, kY1 + (kB3 * dt));
  const Y kY2 = kY1 + ((((kF1 + (kB2 * kTwo)) + (kB3 * kTwo)) + kB4) * kQuanta);

  *pf_prev2 = kF0;
  *pf_prev1 = kF1;
  return kY2;
}

// Steady-state step for third-order Adams-Bashforth:
// 1 RHS evaluation per step using prior derivatives f_{n-2}, f_{n-1}, and f_n.
template <typename T, typename Y, typename F>
constexpr Y Ab3Step(const T& t_i, const Y& y_i, T dt, const F& f, Y* pf_prev2,
                    Y* pf_prev1) {
  assert(pf_prev2 != nullptr && pf_prev1 != nullptr);
  constexpr double kCurrWeight = 23.0 / 12.0;
  constexpr double kPrev1Weight = -16.0 / 12.0;
  constexpr double kPrev2Weight = 5.0 / 12.0;
  const Y kFPrev2 = *pf_prev2;
  const Y kFPrev1 = *pf_prev1;
  const Y kFCurr = f(t_i, y_i);
  *pf_prev2 = kFPrev1;
  *pf_prev1 = kFCurr;
  return y_i + ((((kFCurr * kCurrWeight) + (kFPrev1 * kPrev1Weight)) +
                 (kFPrev2 * kPrev2Weight)) *
                dt);
}

// Cubic Hermite dense output on [0, dt] at normalized tau in [0, 1].
template <typename T, typename Y>
constexpr Y HermiteInterpolate(const Y& y_0, const Y& f_0, const Y& y_1,
                               const Y& f_1, T dt, double tau) {
  constexpr double kTwo = 2.0;
  constexpr double kThree = 3.0;
  const double kTau = std::max(0.0, std::min(1.0, tau));
  const double kOneMinusTau = 1.0 - kTau;
  const double kOneMinusTauSq = kOneMinusTau * kOneMinusTau;
  const double kTauSq = kTau * kTau;
  const double kH00 = (1.0 + (kTwo * kTau)) * kOneMinusTauSq;
  const double kH10 = kTau * kOneMinusTauSq;
  const double kH01 = kTauSq * (kThree - (kTwo * kTau));
  const double kH11 = kTauSq * (kTau - 1.0);
  return (y_0 * kH00) + (f_0 * (dt * kH10)) + (y_1 * kH01) +
         (f_1 * (dt * kH11));
}

// Numerical method friendly container for velocity, position, and time of
// flight
class TrajectoryStateT {
 public:
  constexpr TrajectoryStateT() : time_of_flight_(SecT(0)) {}

  constexpr TrajectoryStateT(CartesianT<FeetT> p, CartesianT<FpsT> v,
                             SecT tof = SecT(0))
      : position_(std::move(p)),
        velocity_(std::move(v)),
        time_of_flight_(std::move(tof)) {}

  constexpr TrajectoryStateT(const TrajectoryStateT&) = default;
  constexpr TrajectoryStateT(TrajectoryStateT&&) noexcept = default;
  constexpr TrajectoryStateT& operator=(const TrajectoryStateT&) = default;
  constexpr TrajectoryStateT& operator=(TrajectoryStateT&&) noexcept = default;
  ~TrajectoryStateT() = default;

  constexpr TrajectoryStateT operator+(const TrajectoryStateT& rhs) const {
    return TrajectoryStateT{position_ + rhs.position_,
                            velocity_ + rhs.velocity_,
                            time_of_flight_ + rhs.time_of_flight_};
  }

  constexpr TrajectoryStateT operator-(const TrajectoryStateT& rhs) const {
    return TrajectoryStateT{position_ - rhs.position_,
                            velocity_ - rhs.velocity_,
                            time_of_flight_ - rhs.time_of_flight_};
  }

  template <typename T>
  constexpr TrajectoryStateT operator+(const T& rhs) const {
    return TrajectoryStateT{position_ + FeetT(ToDouble(rhs)),
                            velocity_ + FpsT(ToDouble(rhs)),
                            time_of_flight_ + SecT(ToDouble(rhs))};
  }

  template <typename T>
  constexpr TrajectoryStateT operator-(const T& rhs) const {
    return TrajectoryStateT{position_ - FeetT(ToDouble(rhs)),
                            velocity_ - FpsT(ToDouble(rhs)),
                            time_of_flight_ - SecT(ToDouble(rhs))};
  }

  template <typename T>
  constexpr TrajectoryStateT operator*(const T& rhs) const {
    return TrajectoryStateT{position_ * FeetT(ToDouble(rhs)),
                            velocity_ * FpsT(ToDouble(rhs)),
                            time_of_flight_ * ToDouble(rhs)};
  }

  template <typename T>
  constexpr TrajectoryStateT operator/(const T& rhs) const {
    return TrajectoryStateT{position_ / FeetT(ToDouble(rhs)),
                            velocity_ / FpsT(ToDouble(rhs)),
                            time_of_flight_ / ToDouble(rhs)};
  }

  template <typename T>
  friend constexpr TrajectoryStateT operator+(const T& lhs,
                                              const TrajectoryStateT& rhs) {
    return rhs + lhs;
  }

  template <typename T>
  friend constexpr TrajectoryStateT operator*(const T& lhs,
                                              const TrajectoryStateT& rhs) {
    return rhs * lhs;
  }

  constexpr CartesianT<FeetT> P() const { return position_; }
  constexpr void P(FeetT input) { position_ = CartesianT<FeetT>(input); }
  constexpr void P(double input) {
    position_ = CartesianT<FeetT>(FeetT(input));
  }

  constexpr CartesianT<FpsT> V() const { return velocity_; }
  constexpr void V(FpsT input) { velocity_ = CartesianT<FpsT>(input); }
  constexpr void V(double input) { velocity_ = CartesianT<FpsT>(FpsT(input)); }

  constexpr SecT TOF() const { return time_of_flight_; }
  constexpr void TOF(SecT input) { time_of_flight_ = input; }

 private:
  struct PriorityLow {};
  struct PriorityHigh : PriorityLow {};

  template <typename T>
  static constexpr auto ToDoubleImpl(const T& val, PriorityHigh tag) noexcept
      -> decltype(val.Value()) {
    (void)tag;
    return val.Value();
  }

  template <typename T>
  static constexpr double ToDoubleImpl(const T& val, PriorityLow tag) noexcept {
    (void)tag;
    return static_cast<double>(val);
  }

  template <typename T>
  static constexpr double ToDouble(const T& val) noexcept {
    return static_cast<double>(ToDoubleImpl(val, PriorityHigh{}));
  }

  CartesianT<FeetT> position_;
  CartesianT<FpsT> velocity_;
  SecT time_of_flight_;
};

}  // namespace lob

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