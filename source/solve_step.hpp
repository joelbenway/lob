// Copyright (c) 2025  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

#pragma once

#include <array>
#include <cstdint>

#include "eng_units.hpp"
#include "helpers.hpp"
#include "lob/lob.h"
#include "ode.hpp"
#include "splines.hpp"

namespace lob {

enum class DensityMode : uint8_t {
  kFixed = 0,
  kLapse = 1,
};

class TrajectoryStepper {
 public:
  TrajectoryStepper(const LobContext& ctx, DensityMode mode) noexcept;

  void Step(TrajectoryStateT* ps);

  TrajectoryStateT InterpolateAt(const TrajectoryStateT& s_prev,
                                 const TrajectoryStateT& s_curr,
                                 FeetT target_x);

 private:
  struct Deriv6 {
    double dy{0.0};
    double dz{0.0};
    double dvx{0.0};
    double dvy{0.0};
    double dvz{0.0};
    double dtof{0.0};
  };

  template <typename RhsFn>
  void StepImpl(TrajectoryStateT* ps, const RhsFn& rhs);

  void StepStartup(TrajectoryStateT* ps, const Deriv6& d0);

  const LobContext* pctx_;
  spline::CurveView curve_;
  double step_size_ft_;
  double w0_;
  double w1_;
  double w2_;
  DensityMode mode_;
  std::array<Deriv6, 2U> hist_{};
  Deriv6 cached_end_{};
  uint8_t stage_{0};
  uint8_t hist_idx_{0};
  bool has_cached_end_{false};
};

void SolveStep(const LobContext& ctx, TrajectoryStateT* ps,
               spline::CurveView* pcurve, FeetT target_x = FeetT(NaN()));
void SolveStepELR(const LobContext& ctx, TrajectoryStateT* ps,
                  spline::CurveView* pcurve, FeetT target_x = FeetT(NaN()));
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