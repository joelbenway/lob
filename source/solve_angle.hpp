// Copyright (c) 2025  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "cartesian.hpp"
#include "constants.hpp"
#include "eng_units.hpp"
#include "helpers.hpp"
#include "lob/lob.h"
#include "ode.hpp"
#include "solve_step.hpp"
#include "splines.hpp"

namespace lob {

namespace constant {
constexpr RadiansT kDefaultAngleTolerance = RadiansT(MoaT(0.01));
constexpr RadiansT kMaxAngle = DegreesT(45);
constexpr RadiansT kMinAngle = kMaxAngle * -1;
constexpr size_t kMaxSolverSteps = 100'000U;
constexpr size_t kMaxZeroSearchSteps = 450'000U;
}  // namespace constant

inline RadiansT FastInverseAngle(RadiansT launch_angle, FeetT residual,
                                 FeetT range) {
  if (range <= FeetT(0.0)) {
    return launch_angle;
  }
  return std::atan(std::tan(launch_angle) - (residual / range).Value());
}

struct SightAnchor {
  FeetT y;
  FeetT z;
};

inline SightAnchor GetSightAnchor(const LobContext& ctx) noexcept {
  return {FeetT(ctx.optic_height), FeetT(ctx.optic_offset)};
}

inline double EstimateDragPerDistance(const LobContext& ctx,
                                      double velocity_fps) noexcept {
  if (ctx.speed_of_sound <= 0.0) {
    return 0.0;
  }
  spline::CurveView drag_curve(spline::kKnots.data(), &ctx.drags[0]);
  const double kMach = velocity_fps / ctx.speed_of_sound;
  const double kCd = drag_curve.Eval(MachT(kMach));
  if (std::isfinite(kCd) && kCd > 0.0 && std::isfinite(ctx.drag_coeff) &&
      ctx.drag_coeff > 0.0) {
    return ctx.drag_coeff * kCd;
  }
  return 0.0;
}

inline RadiansT EstimateAerodynamicSeed(const LobContext& ctx, FeetT range,
                                        FeetT impact_height) noexcept {
  if (!std::isfinite(range.Value()) || range <= FeetT(0.0) ||
      !std::isfinite(ctx.velocity) || ctx.velocity <= 0.0) {
    return RadiansT(0.0);
  }
  const double kDist = range.Value();
  const double kV = ctx.velocity;
  const double kG = kStandardGravityFtPerSecSq;
  const double kKdrag = EstimateDragPerDistance(ctx, kV);
  const double kAnchorY = std::isnan(ctx.optic_height) ? 0.0 : ctx.optic_height;
  const double kImpactY = impact_height.IsNaN() ? 0.0 : impact_height.Value();
  const double kClimb = kAnchorY + kImpactY;
  const double kSightAngle = std::atan(kClimb / kDist);
  const double kDrop =
      (0.5 * kG * kDist / (kV * kV)) * (1.0 + ((2.0 / 3.0) * kKdrag * kDist));
  const double kJump = std::isnan(ctx.aerodynamic_jump)
                           ? 0.0
                           : RadiansT(MoaT(ctx.aerodynamic_jump)).Value();
  const double kSeedAngle = kSightAngle + kDrop - kJump;
  return std::isfinite(kSeedAngle)
             ? std::max(constant::kMinAngle,
                        std::min(constant::kMaxAngle, RadiansT(kSeedAngle)))
             : RadiansT(0.0);
}

inline RadiansT EstimateAzimuthSeed(const LobContext& ctx,
                                    FeetT range) noexcept {
  if (!std::isfinite(range.Value()) || range <= FeetT(0.0)) {
    return RadiansT(0.0);
  }
  const double kOffset = std::isnan(ctx.optic_offset) ? 0.0 : ctx.optic_offset;
  const double kSeed = std::atan(kOffset / range.Value());
  return std::max(constant::kMinAngle,
                  std::min(constant::kMaxAngle, RadiansT(kSeed)));
}

struct ZeroAngles {
  MoaT elevation{NaN()};
  MoaT azimuth{NaN()};
};

namespace detail {
inline TrajectoryStateT MakeInitialState(const LobContext& ctx,
                                         RadiansT launch_angle,
                                         RadiansT launch_azimuth) noexcept {
  const FpsT kVelocity = FpsT(ctx.velocity);
  const double kTheta =
      (launch_angle + RadiansT(MoaT(ctx.aerodynamic_jump))).Value();
  const double kPhi = launch_azimuth.Value();
  return {CartesianT<FeetT>(FeetT(0.0)),
          CartesianT<FpsT>(kVelocity * std::cos(kTheta) * std::cos(kPhi),
                           kVelocity * std::sin(kTheta),
                           kVelocity * std::cos(kTheta) * std::sin(kPhi))};
}

inline TrajectoryStateT MakeInitialState(const LobContext& ctx,
                                         RadiansT launch_angle) noexcept {
  return MakeInitialState(ctx, launch_angle, RadiansT(MoaT(ctx.zero_azimuth)));
}

inline bool IsTerminal(const TrajectoryStateT& s, const LobContext& ctx,
                       double min_speed_sq) noexcept {
  return s.V().X() <= FpsT(0) || s.TOF() >= SecT(ctx.max_time) ||
         s.V().MagnitudeSquared() <= min_speed_sq;
}

inline TrajectoryStateT MakeTerminalState() noexcept {
  return {CartesianT<FeetT>(FeetT(NaN())), CartesianT<FpsT>(FpsT(0.0))};
}

inline TrajectoryStateT FireStateToTarget(const LobContext& ctx,
                                          const TrajectoryStateT& initial,
                                          FeetT range, DensityMode mode,
                                          size_t* remaining_steps = nullptr) {
  TrajectoryStateT s = initial;
  const FpsT kMinimumSpeed = FpsT(ctx.minimum_speed);
  const double kMinSpeedSq = kMinimumSpeed.Value() * kMinimumSpeed.Value();
  TrajectoryStepper stepper(ctx, mode);
  TrajectoryStateT s_prev = s;
  const size_t kStepLimit =
      remaining_steps != nullptr
          ? std::min(*remaining_steps, constant::kMaxSolverSteps)
          : constant::kMaxSolverSteps;
  size_t steps = 0U;
  while (s.P().X() < range) {
    if (IsTerminal(s, ctx, kMinSpeedSq) || steps >= kStepLimit) {
      if (remaining_steps != nullptr) {
        *remaining_steps -= steps;
      }
      return MakeTerminalState();
    }
    s_prev = s;
    stepper.Step(&s);
    ++steps;
    if (s.V().X() <= FpsT(0)) {
      break;
    }
  }
  if (remaining_steps != nullptr) {
    *remaining_steps -= steps;
  }
  TrajectoryStateT at_target;
  if (s.V().X() <= FpsT(0)) {
    if (range > s_prev.P().X() + stepper.StepSize()) {
      return MakeTerminalState();
    }
    at_target = s_prev;
    if (!stepper.StepToTarget(&at_target, range)) {
      return MakeTerminalState();
    }
  } else {
    at_target = stepper.InterpolateAt(s_prev, s, range);
  }
  if (at_target.TOF() > SecT(ctx.max_time) ||
      at_target.V().MagnitudeSquared() < kMinSpeedSq) {
    return MakeTerminalState();
  }
  return at_target;
}

template <typename StepFunc>
inline TrajectoryStateT FireStateToTarget(const LobContext& ctx,
                                          const TrajectoryStateT& initial,
                                          FeetT range, StepFunc step) {
  TrajectoryStateT s = initial;
  const FpsT kMinimumSpeed = FpsT(ctx.minimum_speed);
  const double kMinSpeedSq = kMinimumSpeed.Value() * kMinimumSpeed.Value();
  spline::CurveView drag_curve(spline::kKnots.data(), &ctx.drags[0]);
  while (s.P().X() < range) {
    if (IsTerminal(s, ctx, kMinSpeedSq)) {
      return MakeTerminalState();
    }
    step(ctx, &s, &drag_curve, range);
  }
  return s;
}

template <typename Stepper>
inline FeetT FireToTarget(const LobContext& ctx, FeetT range,
                          FeetT impact_height, RadiansT launch_angle,
                          Stepper stepper) {
  const TrajectoryStateT kAtTarget = FireStateToTarget(
      ctx, MakeInitialState(ctx, launch_angle), range, stepper);
  return kAtTarget.P().Y() - FeetT(ctx.optic_height) - impact_height;
}

inline FeetT FireToTarget(const LobContext& ctx, FeetT range,
                          FeetT impact_height, RadiansT launch_angle,
                          DensityMode mode, size_t* remaining_steps) {
  const TrajectoryStateT kAtTarget = FireStateToTarget(
      ctx, MakeInitialState(ctx, launch_angle), range, mode, remaining_steps);
  return kAtTarget.P().Y() - FeetT(ctx.optic_height) - impact_height;
}

inline bool IsValidLaunchAngle(RadiansT angle) noexcept {
  return angle >= constant::kMinAngle && angle <= constant::kMaxAngle;
}

inline RadiansT ComputeSecantOrGeometricStep(
    RadiansT theta, FeetT f, RadiansT theta_prev, FeetT f_prev, FeetT range,
    bool* used_secant = nullptr) noexcept {
  constexpr double kMinSecantDeltaFt = 1e-12;
  constexpr double kMinSecantAngleRad = 1e-12;
  constexpr double kMinSlopeRatio = 0.25;
  constexpr double kMaxSlopeRatio = 4.0;
  if (used_secant != nullptr) {
    *used_secant = false;
  }
  const double kDf = (f - f_prev).Value();
  const double kDTheta = (theta - theta_prev).Value();
  if (std::abs(kDf) > kMinSecantDeltaFt &&
      std::abs(kDTheta) > kMinSecantAngleRad) {
    const double kSlope = kDf / kDTheta;
    const double kCosTheta = std::cos(theta.Value());
    const double kGeoSlope = range.Value() / (kCosTheta * kCosTheta);
    if (kSlope >= kGeoSlope * kMinSlopeRatio &&
        kSlope <= kGeoSlope * kMaxSlopeRatio) {
      const RadiansT kSecantNext(theta.Value() - (f.Value() / kSlope));
      if (IsValidLaunchAngle(kSecantNext)) {
        if (used_secant != nullptr) {
          *used_secant = true;
        }
        return kSecantNext;
      }
    }
  }
  return FastInverseAngle(theta, f, range);
}

template <typename FireFunc>
inline MoaT SolveAngleWithFire(FeetT range, RadiansT seed, RadiansT tolerance,
                               FireFunc fire) {
  constexpr size_t kMaxIterations = 10;
  RadiansT theta = seed;
  RadiansT theta_prev(0.0);
  FeetT f = fire(theta);
  FeetT f_prev(0.0);
  bool allow_secant = false;
  for (size_t iter = 0; iter < kMaxIterations && std::isfinite(f.Value());
       ++iter) {
    bool used_secant = false;
    const RadiansT kThetaNext =
        allow_secant ? ComputeSecantOrGeometricStep(theta, f, theta_prev,
                                                    f_prev, range, &used_secant)
                     : FastInverseAngle(theta, f, range);
    if (!IsValidLaunchAngle(kThetaNext)) {
      return MoaT(NaN());
    }
    if (std::abs((kThetaNext - theta).Value()) <= tolerance.Value()) {
      return MoaT(kThetaNext);
    }
    const FeetT kFNext = fire(kThetaNext);
    if (!std::isfinite(kFNext.Value()) && used_secant) {
      allow_secant = false;
      continue;
    }
    theta_prev = theta;
    f_prev = f;
    theta = kThetaNext;
    f = kFNext;
    allow_secant = true;
  }
  return MoaT(NaN());
}

struct DeltaAnchor {
  double range_ft{0.0};
  double delta_moa{0.0};
};

class DeltaContinuation {
 public:
  double Predict(double target_range_ft) const noexcept {
    constexpr double kMinRangeGapFt = 1e-6;
    constexpr double kMaxDeltaExtrapMoa = 300.0;
    constexpr double kMaxExtrapRatio = 3.0;
    if (count_ == 0U || !std::isfinite(target_range_ft) ||
        target_range_ft <= 0.0) {
      return 0.0;
    }
    double predicted = 0.0;
    if (count_ == 1U) {
      const double kR1 = a1_.range_ft;
      if (!(kR1 > kMinRangeGapFt)) {
        return 0.0;
      }
      const double kRatio = target_range_ft / kR1;
      if (kRatio < 1.0 || kRatio > kMaxExtrapRatio) {
        return 0.0;
      }
      predicted = a1_.delta_moa * kRatio * kRatio;
    } else {
      const double kDr10 = a1_.range_ft - a0_.range_ft;
      const double kDr21 = a2_.range_ft - a1_.range_ft;
      const double kX2 = target_range_ft - a2_.range_ft;
      if (!(kDr10 > kMinRangeGapFt) || !(kDr21 > kMinRangeGapFt) ||
          kX2 <= 0.0 || kX2 > kMaxExtrapRatio * kDr21) {
        predicted = a2_.delta_moa;
      } else {
        // kDr10 > kMinRangeGapFt and kDr21 > kMinRangeGapFt imply a2 > a1 > a0,
        // so monotonicity of subtraction guarantees kDr20 >= kDr10 >
        // kMinRangeGapFt.
        const double kDr20 = a2_.range_ft - a0_.range_ft;
        const double kD10 = (a1_.delta_moa - a0_.delta_moa) / kDr10;
        const double kD21 = (a2_.delta_moa - a1_.delta_moa) / kDr21;
        const double kD210 = (kD21 - kD10) / kDr20;
        const double kX1 = target_range_ft - a1_.range_ft;
        predicted = a2_.delta_moa + (kD21 * kX2) + (kD210 * kX2 * kX1);
      }
    }
    if (!std::isfinite(predicted)) {
      return 0.0;
    }
    return std::max(-kMaxDeltaExtrapMoa,
                    std::min(kMaxDeltaExtrapMoa, predicted));
  }

  void Record(double range_ft, double delta_moa) noexcept {
    if (count_ == 0U) {
      a1_ = {range_ft, delta_moa};
      count_ = 1U;
      return;
    }
    if (count_ == 1U) {
      a2_ = {range_ft, delta_moa};
      count_ = 2U;
      return;
    }
    a0_ = a1_;
    a1_ = a2_;
    a2_ = {range_ft, delta_moa};
  }

 private:
  DeltaAnchor a0_{0.0, 0.0};
  DeltaAnchor a1_{0.0, 0.0};
  DeltaAnchor a2_{0.0, 0.0};
  uint8_t count_{0U};
};

template <typename Stepper>
inline MoaT SolveAngleImpl(const LobContext& ctx, FeetT range,
                           FeetT impact_height, RadiansT seed,
                           RadiansT tolerance, Stepper stepper) {
  return SolveAngleWithFire(range, seed, tolerance, [&](RadiansT launch_angle) {
    return FireToTarget(ctx, range, impact_height, launch_angle, stepper);
  });
}

inline MoaT SolveAngleImpl(const LobContext& ctx, FeetT range,
                           FeetT impact_height, RadiansT seed,
                           RadiansT tolerance, DensityMode mode,
                           size_t* remaining_steps) {
  return SolveAngleWithFire(range, seed, tolerance, [&](RadiansT launch_angle) {
    return FireToTarget(ctx, range, impact_height, launch_angle, mode,
                        remaining_steps);
  });
}

struct Residual2D {
  FeetT y{NaN()};
  FeetT z{NaN()};
};

inline bool IsFiniteResidual(Residual2D res) noexcept {
  return std::isfinite((res.y + res.z).Value());
}

inline Residual2D FireToTarget2D(const LobContext& ctx, FeetT range,
                                 FeetT impact_height, RadiansT launch_angle,
                                 RadiansT launch_azimuth,
                                 size_t* remaining_steps) {
  const TrajectoryStateT kAtTarget = FireStateToTarget(
      ctx, MakeInitialState(ctx, launch_angle, launch_azimuth), range,
      DensityMode::kFixed, remaining_steps);
  return {kAtTarget.P().Y() - FeetT(ctx.optic_height) - impact_height,
          kAtTarget.P().Z() - FeetT(ctx.optic_offset)};
}

template <typename FireFunc>
inline ZeroAngles SolveZeroAnglesWithFire(FeetT range, RadiansT elevation_seed,
                                          RadiansT azimuth_seed,
                                          RadiansT tolerance, FireFunc fire) {
  constexpr size_t kMaxIterations = 12;
  RadiansT theta = elevation_seed;
  RadiansT phi = azimuth_seed;
  RadiansT theta_prev(0.0);
  RadiansT phi_prev(0.0);
  Residual2D res = fire(theta, phi);
  Residual2D res_prev{};
  bool allow_secant = false;
  for (size_t iter = 0; iter < kMaxIterations && IsFiniteResidual(res);
       ++iter) {
    bool used_theta_secant = false;
    bool used_phi_secant = false;
    const RadiansT kThetaNext =
        allow_secant
            ? ComputeSecantOrGeometricStep(theta, res.y, theta_prev, res_prev.y,
                                           range, &used_theta_secant)
            : FastInverseAngle(theta, res.y, range);
    const RadiansT kPhiNext =
        allow_secant
            ? ComputeSecantOrGeometricStep(phi, res.z, phi_prev, res_prev.z,
                                           range, &used_phi_secant)
            : FastInverseAngle(phi, res.z, range);
    if (!IsValidLaunchAngle(kThetaNext) || !IsValidLaunchAngle(kPhiNext)) {
      return {};
    }
    if (std::abs((kThetaNext - theta).Value()) <= tolerance.Value() &&
        std::abs((kPhiNext - phi).Value()) <= tolerance.Value()) {
      return {MoaT(kThetaNext), MoaT(kPhiNext)};
    }
    const Residual2D kNextRes = fire(kThetaNext, kPhiNext);
    if (!IsFiniteResidual(kNextRes) && (used_theta_secant || used_phi_secant)) {
      allow_secant = false;
      continue;
    }
    theta_prev = theta;
    phi_prev = phi;
    res_prev = res;
    theta = kThetaNext;
    phi = kPhiNext;
    res = kNextRes;
    allow_secant = true;
  }
  return {};
}

template <typename Stepper>
inline FeetT FireToTargetAzimuth(const LobContext& ctx, FeetT range,
                                 RadiansT launch_azimuth, Stepper stepper) {
  const TrajectoryStateT kAtTarget = FireStateToTarget(
      ctx,
      MakeInitialState(ctx, RadiansT(MoaT(ctx.zero_angle)), launch_azimuth),
      range, stepper);
  return kAtTarget.P().Z() - FeetT(ctx.optic_offset);
}

inline FeetT FireToTargetAzimuth(const LobContext& ctx, FeetT range,
                                 RadiansT launch_azimuth, DensityMode mode,
                                 size_t* remaining_steps) {
  const TrajectoryStateT kAtTarget = FireStateToTarget(
      ctx,
      MakeInitialState(ctx, RadiansT(MoaT(ctx.zero_angle)), launch_azimuth),
      range, mode, remaining_steps);
  return kAtTarget.P().Z() - FeetT(ctx.optic_offset);
}

template <typename Stepper>
inline MoaT SolveAngleAzimuthImpl(const LobContext& ctx, FeetT range,
                                  RadiansT seed, RadiansT tolerance,
                                  Stepper stepper) {
  return SolveAngleWithFire(
      range, seed, tolerance, [&](RadiansT launch_azimuth) {
        return FireToTargetAzimuth(ctx, range, launch_azimuth, stepper);
      });
}

inline MoaT SolveAngleAzimuthImpl(const LobContext& ctx, FeetT range,
                                  RadiansT seed, RadiansT tolerance,
                                  DensityMode mode, size_t* remaining_steps) {
  return SolveAngleWithFire(
      range, seed, tolerance, [&](RadiansT launch_azimuth) {
        return FireToTargetAzimuth(ctx, range, launch_azimuth, mode,
                                   remaining_steps);
      });
}
}  // namespace detail

inline MoaT SolveAngle(const LobContext& ctx, FeetT range,
                       FeetT impact_height = FeetT(0.0),
                       RadiansT seed = RadiansT(NaN()),
                       RadiansT tolerance = constant::kDefaultAngleTolerance,
                       size_t* remaining_steps = nullptr) {
  const RadiansT kEffectiveSeed =
      std::isnan(seed.Value())
          ? EstimateAerodynamicSeed(ctx, range, impact_height)
          : seed;
  return detail::SolveAngleImpl(ctx, range, impact_height, kEffectiveSeed,
                                tolerance, DensityMode::kFixed,
                                remaining_steps);
}

inline MoaT SolveAngleAzimuth(
    const LobContext& ctx, FeetT range, RadiansT seed = RadiansT(NaN()),
    RadiansT tolerance = constant::kDefaultAngleTolerance,
    size_t* remaining_steps = nullptr) {
  const RadiansT kEffectiveSeed =
      std::isnan(seed.Value()) ? EstimateAzimuthSeed(ctx, range) : seed;
  return detail::SolveAngleAzimuthImpl(ctx, range, kEffectiveSeed, tolerance,
                                       DensityMode::kFixed, remaining_steps);
}

inline MoaT SolveAngleELRWithState(
    const LobContext& ctx, FeetT range, FeetT impact_height, RadiansT seed,
    TrajectoryStateT* pout_state,
    RadiansT tolerance = constant::kDefaultAngleTolerance) {
  const RadiansT kEffectiveSeed =
      std::isnan(seed.Value())
          ? EstimateAerodynamicSeed(ctx, range, impact_height)
          : seed;
  const MoaT kAngle = detail::SolveAngleWithFire(
      range, kEffectiveSeed, tolerance, [&](RadiansT launch_angle) {
        const TrajectoryStateT kAtTarget = detail::FireStateToTarget(
            ctx, detail::MakeInitialState(ctx, launch_angle), range,
            DensityMode::kLapse, nullptr);
        return kAtTarget.P().Y() - FeetT(ctx.optic_height) - impact_height;
      });
  if (!kAngle.IsNaN()) {
    // SolveAngleWithFire may return the last step before firing it, so
    // evaluate the returned angle rather than a stale shot.
    const TrajectoryStateT kAtTarget = detail::FireStateToTarget(
        ctx, detail::MakeInitialState(ctx, RadiansT(kAngle)), range,
        DensityMode::kLapse, nullptr);
    if (pout_state != nullptr) {
      *pout_state = kAtTarget;
    }
    // Unreachable shots report NaN Y; folding it into the angle fails the
    // solve.
    const FeetT kMiss = kAtTarget.P().Y() - kAtTarget.P().Y();
    return MoaT(kAngle.Value() + kMiss.Value());
  }
  return kAngle;
}

inline MoaT SolveAngleELR(
    const LobContext& ctx, FeetT range, FeetT impact_height = FeetT(0.0),
    RadiansT seed = RadiansT(NaN()),
    RadiansT tolerance = constant::kDefaultAngleTolerance) {
  return SolveAngleELRWithState(ctx, range, impact_height, seed, nullptr,
                                tolerance);
}

inline ZeroAngles SolveZeroAngles(
    const LobContext& ctx, FeetT range, FeetT impact_height = FeetT(0.0),
    RadiansT elevation_seed = RadiansT(NaN()),
    RadiansT azimuth_seed = RadiansT(NaN()),
    RadiansT tolerance = constant::kDefaultAngleTolerance,
    size_t* remaining_steps = nullptr) {
  const RadiansT kThetaSeed =
      std::isnan(elevation_seed.Value())
          ? EstimateAerodynamicSeed(ctx, range, impact_height)
          : elevation_seed;
  const RadiansT kPhiSeed = std::isnan(azimuth_seed.Value())
                                ? EstimateAzimuthSeed(ctx, range)
                                : azimuth_seed;
  return detail::SolveZeroAnglesWithFire(
      range, kThetaSeed, kPhiSeed, tolerance,
      [&](RadiansT launch_angle, RadiansT launch_azimuth) {
        return detail::FireToTarget2D(ctx, range, impact_height, launch_angle,
                                      launch_azimuth, remaining_steps);
      });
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
