// Copyright (c) 2025  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

#include "wind.hpp"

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
namespace {
double ComputeInvCosRangeAngle(const LobContext& ctx) noexcept {
  const double kGravityY = ctx.gravity.y;
  const double kGravityMagnitude =
      std::sqrt((ctx.gravity.x * ctx.gravity.x) + (kGravityY * kGravityY));
  return (kGravityMagnitude > 0.0 && -kGravityY > 0.0)
             ? (kGravityMagnitude / -kGravityY)
             : 1.0;
}
}  // namespace

WindSampler::WindSampler(const LobContext& ctx) noexcept
    : pnodes_(&ctx.wind_nodes[0]),
      count_(std::min<size_t>(ctx.wind_count, LOB_WIND_POINTS)),
      has_shear_(HasWindShear(ctx.wind_shear_exponent)) {
  if (count_ > 1U) {
    for (size_t i = 0; i + 1U < count_; ++i) {
      const double kLen = static_cast<double>(pnodes_[i + 1U].range_ft) -
                          static_cast<double>(pnodes_[i].range_ft);
      segment_inv_len_.at(i) = kLen > 0.0 ? 1.0 / kLen : 0.0;
    }
  }
  if (has_shear_) {
    constexpr double kTwo = 2.0;
    constexpr double kThree = 3.0;
    constexpr double kSubStep = 1.0 / static_cast<double>(kShearSubSegments);
    inv_cos_range_angle_ = ComputeInvCosRangeAngle(ctx);
    const double kAlpha = ctx.wind_shear_exponent;
    const double kTwoPowAlpha = std::pow(kTwo, kAlpha);
    pow2_alpha_.at(0) = 1.0;
    for (size_t octave = 1U; octave < kMaxOctaves; ++octave) {
      pow2_alpha_.at(octave) = pow2_alpha_.at(octave - 1U) * kTwoPowAlpha;
    }
    double y0 = 1.0;
    double d0 = kSubStep * kAlpha;
    for (size_t seg = 0U; seg < kShearSubSegments; ++seg) {
      const double kX1 = 1.0 + (static_cast<double>(seg + 1U) * kSubStep);
      const double kY1 = (seg + 1U == kShearSubSegments)
                             ? kTwoPowAlpha
                             : std::pow(kX1, kAlpha);
      const double kD1 = kSubStep * kAlpha * (kY1 / kX1);
      const double kDeltaY = kY1 - y0;
      shear_coefs_.at(seg).at(0) = y0;
      shear_coefs_.at(seg).at(1) = d0;
      shear_coefs_.at(seg).at(2) = (kThree * kDeltaY) - (kTwo * d0) - kD1;
      shear_coefs_.at(seg).at(3) = (d0 + kD1) - (kTwo * kDeltaY);
      y0 = kY1;
      d0 = kD1;
    }
  }
}

CartesianT<FpsT> WindSampler::SampleSlow(const TrajectoryStateT& s) noexcept {
  const CartesianT<FpsT> kWind = SampleBaseWind(s.P().X().Value());
  if (has_shear_) {
    constexpr double kMinWindHeightFt = 1.0;
    constexpr double kMaxWindHeightFt = 300.0;
    double height_ft =
        (s.P().Y().Value() * inv_cos_range_angle_) + kWindReferenceHeightFt;
    if (height_ft < kMinWindHeightFt) {
      height_ft = kMinWindHeightFt;
    } else if (height_ft > kMaxWindHeightFt) {
      height_ft = kMaxWindHeightFt;
    }
    return kWind * EvaluateShearFactor(height_ft);
  }
  return kWind;
}

CartesianT<FpsT> WindSampler::SampleBaseWind(double downrange_ft) noexcept {
  if (count_ == 1U || !(downrange_ft > 0.0)) {
    return {FpsT(pnodes_[0].x_fps), FpsT(pnodes_[0].y_fps),
            FpsT(pnodes_[0].z_fps)};
  }
  const size_t kLastIdx = count_ - 1U;
  if (downrange_ft >= static_cast<double>(pnodes_[kLastIdx].range_ft)) {
    return {FpsT(pnodes_[kLastIdx].x_fps), FpsT(pnodes_[kLastIdx].y_fps),
            FpsT(pnodes_[kLastIdx].z_fps)};
  }
  while (segment_idx_ + 1U < kLastIdx &&
         downrange_ft >
             static_cast<double>(pnodes_[segment_idx_ + 1U].range_ft)) {
    ++segment_idx_;
  }
  while (segment_idx_ > 0U &&
         downrange_ft < static_cast<double>(pnodes_[segment_idx_].range_ft)) {
    --segment_idx_;
  }
  const auto kStartRange = static_cast<double>(pnodes_[segment_idx_].range_ft);
  const double kT =
      (downrange_ft - kStartRange) * segment_inv_len_.at(segment_idx_);
  const LobWindNode& a = pnodes_[segment_idx_];
  const LobWindNode& b = pnodes_[segment_idx_ + 1U];
  return {Lerp(FpsT(a.x_fps), FpsT(b.x_fps), kT),
          Lerp(FpsT(a.y_fps), FpsT(b.y_fps), kT),
          Lerp(FpsT(a.z_fps), FpsT(b.z_fps), kT)};
}

double WindSampler::EvaluateShearFactor(double height_ft) const noexcept {
  constexpr double kDouble = 2.0;
  int exp = 0;
  const double kMantissa = std::frexp(height_ft, &exp) * kDouble;
  exp -= 1;
  assert(exp >= 0 && static_cast<size_t>(exp) < kMaxOctaves);
  const double kScaled =
      (kMantissa - 1.0) * static_cast<double>(kShearSubSegments);
  const auto kSeg = static_cast<size_t>(kScaled);
  assert(kSeg < kShearSubSegments);
  const double kT = kScaled - static_cast<double>(kSeg);
  const auto& coefs = shear_coefs_.at(kSeg);
  const double kMAlpha =
      coefs.at(0) +
      (kT * (coefs.at(1) + (kT * (coefs.at(2) + (kT * coefs.at(3))))));
  return kMAlpha * pow2_alpha_.at(static_cast<size_t>(exp));
}

CartesianT<FpsT> GetWind(const LobContext& ctx, const TrajectoryStateT& s,
                         size_t count) noexcept {
  count = std::min<size_t>(count, LOB_WIND_POINTS);
  const LobWindNode* pnodes = &ctx.wind_nodes[0];
  FpsT wind_x(pnodes[0].x_fps);
  FpsT wind_y(pnodes[0].y_fps);
  FpsT wind_z(pnodes[0].z_fps);
  const FeetT kDownrange = s.P().X();
  if (count > 1 && kDownrange > FeetT(0.0)) {
    FeetT previous_range(pnodes[0].range_ft);
    FpsT previous_x = wind_x;
    FpsT previous_y = wind_y;
    FpsT previous_z = wind_z;
    bool interpolated = false;
    for (size_t i = 1; i < count; ++i) {
      const FeetT kNodeRange(pnodes[i].range_ft);
      const FpsT kNodeX(pnodes[i].x_fps);
      const FpsT kNodeY(pnodes[i].y_fps);
      const FpsT kNodeZ(pnodes[i].z_fps);
      if (kDownrange <= kNodeRange) {
        const FeetT kSegment = kNodeRange - previous_range;
        const double kT =
            kSegment > FeetT(0.0)
                ? ((kDownrange - previous_range) / kSegment).Value()
                : 0.0;
        wind_x = Lerp(previous_x, kNodeX, kT);
        wind_y = Lerp(previous_y, kNodeY, kT);
        wind_z = Lerp(previous_z, kNodeZ, kT);
        interpolated = true;
        break;
      }
      previous_range = kNodeRange;
      previous_x = kNodeX;
      previous_y = kNodeY;
      previous_z = kNodeZ;
    }
    if (!interpolated) {
      wind_x = previous_x;
      wind_y = previous_y;
      wind_z = previous_z;
    }
  }

  if (HasWindShear(ctx.wind_shear_exponent)) {
    constexpr FeetT kMinWindHeightFt(1.0);
    constexpr FeetT kMaxWindHeightFt(300.0);
    const double kGravityY = ctx.gravity.y;
    const double kGravityMagnitude =
        std::sqrt((ctx.gravity.x * ctx.gravity.x) + (kGravityY * kGravityY));
    const double kCosRangeAngle = (kGravityMagnitude > 0.0 && -kGravityY > 0.0)
                                      ? -kGravityY / kGravityMagnitude
                                      : 1.0;
    FeetT height_above_shot_plane =
        FeetT(s.P().Y().Value() / kCosRangeAngle) + kWindReferenceHeightFt;
    if (!(height_above_shot_plane > kMinWindHeightFt)) {
      height_above_shot_plane = kMinWindHeightFt;
    }
    if (!(height_above_shot_plane < kMaxWindHeightFt)) {
      height_above_shot_plane = kMaxWindHeightFt;
    }
    const double kHeightFactor = CalculatePowerLawWindFactor(
        height_above_shot_plane, FeetT(kWindReferenceHeightFt),
        ctx.wind_shear_exponent);
    wind_x *= kHeightFactor;
    wind_y *= kHeightFactor;
    wind_z *= kHeightFactor;
  }
  return {wind_x, wind_y, wind_z};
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
