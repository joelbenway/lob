// Copyright (c) 2025  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

#pragma once

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>

#include "calc.hpp"
#include "cartesian.hpp"
#include "constants.hpp"
#include "eng_units.hpp"
#include "lob/lob.h"
#include "ode.hpp"

namespace lob {

inline bool HasWindShear(double exponent) noexcept {
  return std::fabs(exponent) > 0.0;
}

class WindSampler {
 public:
  static constexpr size_t kMaxOctaves = 9U;
  static constexpr size_t kShearSubSegments = 8U;
  static constexpr size_t kCoefsPerSegment = 4U;

  explicit WindSampler(const LobContext& ctx) noexcept;

  CartesianT<FpsT> Sample(const TrajectoryStateT& s) noexcept {
    if (count_ == 0U) {
      return {FpsT(0.0), FpsT(0.0), FpsT(0.0)};
    }
    if (count_ == 1U && !has_shear_) {
      return {FpsT(pnodes_[0].x_fps), FpsT(pnodes_[0].y_fps),
              FpsT(pnodes_[0].z_fps)};
    }
    return SampleSlow(s);
  }

 private:
  CartesianT<FpsT> SampleSlow(const TrajectoryStateT& s) noexcept;
  CartesianT<FpsT> SampleBaseWind(double downrange_ft) noexcept;
  double EvaluateShearFactor(double height_ft) const noexcept;

  const LobWindNode* pnodes_;
  size_t count_{0U};
  size_t segment_idx_{0U};
  double inv_cos_range_angle_{1.0};
  std::array<double, LOB_WIND_POINTS - 1U> segment_inv_len_{};
  std::array<double, kMaxOctaves> pow2_alpha_{};
  std::array<std::array<double, kCoefsPerSegment>, kShearSubSegments>
      shear_coefs_{};
  bool has_shear_{false};
};

CartesianT<FpsT> GetWind(const LobContext& ctx, const TrajectoryStateT& s,
                         size_t count) noexcept;

inline CartesianT<FpsT> GetWind(const LobContext& ctx,
                                const TrajectoryStateT& s) noexcept {
  const LobWindNode* pnodes = &ctx.wind_nodes[0];
  const size_t kCount = std::min<size_t>(ctx.wind_count, LOB_WIND_POINTS);
  if (kCount == 0) {
    return {FpsT(0.0), FpsT(0.0), FpsT(0.0)};
  }
  const bool kShear = HasWindShear(ctx.wind_shear_exponent);
  if (kCount == 1 && !kShear) {
    return {FpsT(pnodes[0].x_fps), FpsT(pnodes[0].y_fps),
            FpsT(pnodes[0].z_fps)};
  }
  return GetWind(ctx, s, kCount);
}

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
