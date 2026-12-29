// Copyright (c) 2025  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

#include "solve_step.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>

#include "cartesian.hpp"
#include "constants.hpp"
#include "eng_units.hpp"
#include "lob/lob.h"
#include "ode.hpp"
#include "splines.hpp"
#include "wind.hpp"

namespace lob {
namespace {
inline double DotGravity(const LobContext& ctx,
                         const TrajectoryStateT& s) noexcept {
  return (s.P().X().Value() * ctx.gravity.x) +
         (s.P().Y().Value() * ctx.gravity.y);
}

inline double GetDimensionlessAltitude(const LobContext& ctx,
                                       const TrajectoryStateT& s) noexcept {
  return -ctx.k_lapse * DotGravity(ctx, s);
}

inline double GetGravityScale(const LobContext& ctx, double g_dot_r) noexcept {
  const double kScale =
      1.0 + (g_dot_r * (ctx.gravity_c1 + (ctx.gravity_c2 * g_dot_r)));
  return std::max(gravity::kMinGravityScale, kScale);
}

inline double GetScaledDragCoeff(const LobContext& ctx, double u) noexcept {
  constexpr double kAlpha =
      (isa::kHydrostaticExponent - 1.0) / (2.0 * isa::kHydrostaticExponent);
  const double kDensityRatio = 1.0 - (u * (1.0 - (kAlpha * u)));
  return ctx.drag_coeff * kDensityRatio;
}

inline double GetScaledInvSpeedOfSound(double inv_sos, double u) noexcept {
  constexpr double kBeta = 1.0 / (2.0 * isa::kHydrostaticExponent);
  constexpr double kMinSpeedOfSoundRatio = 0.05;
  return inv_sos / std::max(kMinSpeedOfSoundRatio, 1.0 - (kBeta * u));
}

inline double GetCd(spline::CurveView* pcurve, MachT mach,
                    double drag_coeff) noexcept {
  return pcurve->Eval(mach) * drag_coeff;
}

inline CartesianT<FpsT> GetDvDt(const LobContext& ctx,
                                const TrajectoryStateT& s,
                                const CartesianT<FpsT>& air_vel, FpsT air_speed,
                                double cd, double gravity_scale) noexcept {
  const double kScale = -cd * air_speed.Value();
  CartesianT<FpsT> dv_dt = air_vel * kScale;
  dv_dt.X(dv_dt.X() - s.V().Y() * ctx.coriolis.cos_l_sin_a -
          s.V().Z() * ctx.coriolis.sin_l);
  dv_dt.Y(dv_dt.Y() + s.V().X() * ctx.coriolis.cos_l_sin_a +
          s.V().Z() * ctx.coriolis.cos_l_cos_a);
  dv_dt.Z(dv_dt.Z() + s.V().X() * ctx.coriolis.sin_l -
          s.V().Y() * ctx.coriolis.cos_l_cos_a);
  dv_dt.X(dv_dt.X() + (ctx.gravity.x * gravity_scale));
  dv_dt.Y(dv_dt.Y() + (ctx.gravity.y * gravity_scale));
  return dv_dt;
}

inline bool HasAnyWind(const LobContext& ctx) noexcept {
  const double kW0MagSq = (ctx.wind_nodes[0].x_fps * ctx.wind_nodes[0].x_fps) +
                          (ctx.wind_nodes[0].y_fps * ctx.wind_nodes[0].y_fps) +
                          (ctx.wind_nodes[0].z_fps * ctx.wind_nodes[0].z_fps);
  return ctx.wind_count > 1U || kW0MagSq > 0.0;
}

inline detail::Deriv6 DsDxCore6(const LobContext& ctx,
                                const TrajectoryStateT& s,
                                spline::CurveView* pcurve, WindSampler* pwind,
                                double drag_coeff, double inv_speed_of_sound,
                                double gravity_scale, bool has_wind) noexcept {
  const FpsT kVx = s.V().X();
  if (kVx <= FpsT(0)) {
    return {};
  }
  const double kDtDx = 1.0 / kVx.Value();
  const CartesianT<FpsT> kAirVel =
      has_wind ? (s.V() - pwind->Sample(s)) : s.V();
  const FpsT kAirSpeed = kAirVel.Magnitude();
  const MachT kMach(kAirSpeed.Value() * inv_speed_of_sound);
  const double kCd = GetCd(pcurve, kMach, drag_coeff);
  const CartesianT<FpsT> kDvDt =
      GetDvDt(ctx, s, kAirVel, kAirSpeed, kCd, gravity_scale);
  return {s.V().Y().Value() * kDtDx, s.V().Z().Value() * kDtDx,
          kDvDt.X().Value() * kDtDx, kDvDt.Y().Value() * kDtDx,
          kDvDt.Z().Value() * kDtDx, kDtDx};
}

inline detail::Deriv6 DsDx6(const LobContext& ctx, const TrajectoryStateT& s,
                            spline::CurveView* pcurve, WindSampler* pwind,
                            double inv_speed_of_sound, bool has_wind) noexcept {
  return DsDxCore6(ctx, s, pcurve, pwind, ctx.drag_coeff, inv_speed_of_sound,
                   1.0, has_wind);
}

inline detail::Deriv6 DsDxELR6(const LobContext& ctx, const TrajectoryStateT& s,
                               spline::CurveView* pcurve, WindSampler* pwind,
                               double inv_speed_of_sound,
                               bool has_wind) noexcept {
  const double kGDotR = DotGravity(ctx, s);
  const double kU = -ctx.k_lapse * kGDotR;
  const double kScaledDragCoeff = GetScaledDragCoeff(ctx, kU);
  const double kScaledInvSos = GetScaledInvSpeedOfSound(inv_speed_of_sound, kU);
  const double kGravityScale = GetGravityScale(ctx, kGDotR);
  return DsDxCore6(ctx, s, pcurve, pwind, kScaledDragCoeff, kScaledInvSos,
                   kGravityScale, has_wind);
}

inline TrajectoryStateT DerivToState(const detail::Deriv6& d) noexcept {
  return {CartesianT<FeetT>(FeetT(1.0), FeetT(d.dy), FeetT(d.dz)),
          CartesianT<FpsT>(FpsT(d.dvx), FpsT(d.dvy), FpsT(d.dvz)),
          SecT(d.dtof)};
}

inline TrajectoryStateT DsDxCore(const LobContext& ctx,
                                 const TrajectoryStateT& s,
                                 spline::CurveView* pcurve, WindSampler* pwind,
                                 double drag_coeff, double inv_speed_of_sound,
                                 double gravity_scale) noexcept {
  if (s.V().X() <= FpsT(0)) {
    return {CartesianT<FeetT>(FeetT(0)), CartesianT<FpsT>(FpsT(0))};
  }
  return DerivToState(DsDxCore6(ctx, s, pcurve, pwind, drag_coeff,
                                inv_speed_of_sound, gravity_scale,
                                HasAnyWind(ctx)));
}

TrajectoryStateT DsDx(const LobContext& ctx, const TrajectoryStateT& s,
                      spline::CurveView* pcurve, WindSampler* pwind,
                      double inv_speed_of_sound) noexcept {
  return DsDxCore(ctx, s, pcurve, pwind, ctx.drag_coeff, inv_speed_of_sound,
                  1.0);
}

TrajectoryStateT DsDxELR(const LobContext& ctx, const TrajectoryStateT& s,
                         spline::CurveView* pcurve, WindSampler* pwind,
                         double inv_speed_of_sound) noexcept {
  const double kGDotR = DotGravity(ctx, s);
  const double kU = -ctx.k_lapse * kGDotR;
  const double kScaledDragCoeff = GetScaledDragCoeff(ctx, kU);
  const double kScaledInvSos = GetScaledInvSpeedOfSound(inv_speed_of_sound, kU);
  const double kGravityScale = GetGravityScale(ctx, kGDotR);
  return DsDxCore(ctx, s, pcurve, pwind, kScaledDragCoeff, kScaledInvSos,
                  kGravityScale);
}

inline FeetT ResolveStepSize(const LobContext& ctx) noexcept {
  return ctx.step_size == 0 ? FeetT(YardT(1))
                            : static_cast<FeetT>(InchT(ctx.step_size));
}

inline FeetT ComputeStep(const LobContext& ctx, const TrajectoryStateT& s,
                         FeetT target_x) noexcept {
  const FeetT kStepSize = ResolveStepSize(ctx);
  return target_x > s.P().X() ? std::min(target_x - s.P().X(), kStepSize)
                              : kStepSize;
}

struct RawState {
  double x;
  double y;
  double z;
  double vx;
  double vy;
  double vz;
  double tof;
};

inline TrajectoryStateT ToTrajectoryState(const RawState& st) noexcept {
  return {CartesianT<FeetT>(FeetT(st.x), FeetT(st.y), FeetT(st.z)),
          CartesianT<FpsT>(FpsT(st.vx), FpsT(st.vy), FpsT(st.vz)),
          SecT(st.tof)};
}

inline double HermiteScalar(double y0, double f0, double y1, double f1,
                            double h00, double h10, double h01,
                            double h11) noexcept {
  return (((y0 * h00) + (f0 * h10)) + (y1 * h01)) + (f1 * h11);
}

// Fritsch-Carlson monotone cubic Hermite for time-of-flight: preserves exact
// cubic Hermite on well-resolved steps (alpha^2 + beta^2 <= 9) and scales
// endpoint slopes inside the monotonicity disk when deceleration within a
// coarse step would otherwise invert or drive interpolated time negative.
inline double MonotoneHermiteTof(double y0, double d0, double y1, double d1,
                                 double span, double h00, double h10,
                                 double h01, double h11) noexcept {
  constexpr double kMaxNormSq = 9.0;
  constexpr double kMaxNorm = 3.0;
  if (!(y1 > y0)) {
    return y0;
  }
  const double kDelta = (y1 - y0) / span;
  const double kAlpha = d0 / kDelta;
  const double kBeta = d1 / kDelta;
  const double kNormSq = (kAlpha * kAlpha) + (kBeta * kBeta);
  double scaled_d0 = d0;
  double scaled_d1 = d1;
  if (kNormSq > kMaxNormSq) {
    const double kScale = kMaxNorm / std::sqrt(kNormSq);
    scaled_d0 *= kScale;
    scaled_d1 *= kScale;
  }
  const double kVal =
      HermiteScalar(y0, scaled_d0, y1, scaled_d1, h00, h10, h01, h11);
  return std::max(y0, std::min(y1, kVal));
}
constexpr double kAdamsBashforthCurrWeight = 23.0 / 12.0;
constexpr double kAdamsBashforthPrev1Weight = -16.0 / 12.0;
constexpr double kAdamsBashforthPrev2Weight = 5.0 / 12.0;
}  // namespace

TrajectoryStepper::TrajectoryStepper(const LobContext& ctx,
                                     DensityMode mode) noexcept
    : pctx_(&ctx),
      curve_(spline::kKnots.data(), &ctx.drags[0]),
      wind_(ctx),
      inv_speed_of_sound_(
          (assert(ctx.speed_of_sound > 0.0), 1.0 / ctx.speed_of_sound)),
      step_size_ft_(ResolveStepSize(ctx).Value()),
      w0_(step_size_ft_ * kAdamsBashforthCurrWeight),
      w1_(step_size_ft_ * kAdamsBashforthPrev1Weight),
      w2_(step_size_ft_ * kAdamsBashforthPrev2Weight),
      mode_(mode),
      has_wind_(HasAnyWind(ctx)) {}

bool TrajectoryStepper::StepRK4(TrajectoryStateT* ps, const detail::Deriv6& d0,
                                double step_ft) noexcept {
  const TrajectoryStateT kPrev = *ps;
  const TrajectoryStateT k1 = DerivToState(d0);
  const FeetT kStep(step_ft);
  bool stage_stalled = false;
  auto eval = [&](FeetT, const TrajectoryStateT& s) noexcept {
    if (!(s.V().X() > FpsT(0))) {
      stage_stalled = true;
      return TrajectoryStateT{CartesianT<FeetT>(FeetT(0)),
                              CartesianT<FpsT>(FpsT(0))};
    }
    return mode_ == DensityMode::kLapse
               ? DsDxELR(*pctx_, s, &curve_, &wind_, inv_speed_of_sound_)
               : DsDx(*pctx_, s, &curve_, &wind_, inv_speed_of_sound_);
  };
  *ps = RungeKuttaStepFromK1(FeetT(0), *ps, k1, kStep, eval);
  if (stage_stalled || !(ps->V().X() > FpsT(0))) {
    if (!std::isfinite(ps->P().X().Value() + ps->P().Y().Value() +
                       ps->P().Z().Value() + ps->TOF().Value())) {
      *ps = kPrev;
    }
    ps->V(FpsT(0));
    return false;
  }
  return true;
}

void TrajectoryStepper::StepStartup(TrajectoryStateT* ps,
                                    const detail::Deriv6& d0) noexcept {
  (void)StepRK4(ps, d0, step_size_ft_);
  (next_is_one_ ? hist1_ : hist0_) = d0;
  next_is_one_ = !next_is_one_;
  ++stage_;
}

bool TrajectoryStepper::StepToTarget(TrajectoryStateT* ps,
                                     FeetT target_x) noexcept {
  assert(ps != nullptr);
  assert(stage_ > 0U);
  constexpr double kMaxRecoveryStepFt = 3.0;
  const double kSpan = target_x.Value() - ps->P().X().Value();
  if (!(kSpan > 0.0)) {
    return true;
  }
  const auto kSubsteps =
      static_cast<uint32_t>(std::ceil(kSpan / kMaxRecoveryStepFt));
  const double kSubStep = kSpan / static_cast<double>(kSubsteps);
  detail::Deriv6 d0 = next_is_one_ ? hist0_ : hist1_;
  for (uint32_t i = 0U; i < kSubsteps; ++i) {
    if (i > 0U) {
      d0 = mode_ == DensityMode::kLapse
               ? DsDxELR6(*pctx_, *ps, &curve_, &wind_, inv_speed_of_sound_,
                          has_wind_)
               : DsDx6(*pctx_, *ps, &curve_, &wind_, inv_speed_of_sound_,
                       has_wind_);
    }
    if (!StepRK4(ps, d0, kSubStep)) {
      return false;
    }
  }
  return true;
}

void TrajectoryStepper::Step(TrajectoryStateT* ps) noexcept {
  assert(ps != nullptr);
  constexpr uint8_t kSteadyStage = 2U;
  if (!(ps->V().X() > FpsT(0))) {
    ps->V(FpsT(0));
    has_cached_end_ = false;
    return;
  }
  detail::Deriv6 d0 = cached_end_;
  if (!has_cached_end_) {
    d0 = mode_ == DensityMode::kLapse ? DsDxELR6(*pctx_, *ps, &curve_, &wind_,
                                                 inv_speed_of_sound_, has_wind_)
                                      : DsDx6(*pctx_, *ps, &curve_, &wind_,
                                              inv_speed_of_sound_, has_wind_);
  }
  has_cached_end_ = false;

  if (stage_ < kSteadyStage) {
    StepStartup(ps, d0);
    return;
  }

  const detail::Deriv6& d1 = next_is_one_ ? hist0_ : hist1_;
  const detail::Deriv6& d2 = next_is_one_ ? hist1_ : hist0_;
  RawState next{};
  next.x = ps->P().X().Value() + step_size_ft_;
  next.y =
      ps->P().Y().Value() + (((d0.dy * w0_) + (d1.dy * w1_)) + (d2.dy * w2_));
  next.z =
      ps->P().Z().Value() + (((d0.dz * w0_) + (d1.dz * w1_)) + (d2.dz * w2_));
  next.vx = ps->V().X().Value() +
            (((d0.dvx * w0_) + (d1.dvx * w1_)) + (d2.dvx * w2_));
  next.vy = ps->V().Y().Value() +
            (((d0.dvy * w0_) + (d1.dvy * w1_)) + (d2.dvy * w2_));
  next.vz = ps->V().Z().Value() +
            (((d0.dvz * w0_) + (d1.dvz * w1_)) + (d2.dvz * w2_));
  const double kDeltaTof =
      ((d0.dtof * w0_) + (d1.dtof * w1_)) + (d2.dtof * w2_);
  next.tof = ps->TOF().Value() +
             (kDeltaTof >= 0.0 ? kDeltaTof : (d0.dtof * step_size_ft_));
  (next_is_one_ ? hist1_ : hist0_) = d0;
  next_is_one_ = !next_is_one_;

  if (!(next.vx > 0.0)) {
    next.vx = 0.0;
    next.vy = 0.0;
    next.vz = 0.0;
  }
  *ps = ToTrajectoryState(next);
}

TrajectoryStateT TrajectoryStepper::InterpolateAt(
    const TrajectoryStateT& s_prev, const TrajectoryStateT& s_curr,
    FeetT target_x, bool snap_endpoints) noexcept {
  constexpr double kSnapTolFt = 1e-9;
  constexpr double kTwo = 2.0;
  constexpr double kThree = 3.0;
  const double kX0 = s_prev.P().X().Value();
  const double kX1 = s_curr.P().X().Value();
  const double kSpan = kX1 - kX0;
  const double kSnap = snap_endpoints ? kSnapTolFt : 0.0;
  if (!(kSpan > 0.0) || std::abs(target_x.Value() - kX1) <= kSnap) {
    return s_curr;
  }
  if (std::abs(target_x.Value() - kX0) <= kSnap) {
    return s_prev;
  }
  assert(stage_ > 0U);
  if (!has_cached_end_) {
    cached_end_ = mode_ == DensityMode::kLapse
                      ? DsDxELR6(*pctx_, s_curr, &curve_, &wind_,
                                 inv_speed_of_sound_, has_wind_)
                      : DsDx6(*pctx_, s_curr, &curve_, &wind_,
                              inv_speed_of_sound_, has_wind_);
    has_cached_end_ = true;
  }
  const detail::Deriv6& d0 = next_is_one_ ? hist0_ : hist1_;
  const detail::Deriv6& d1 = cached_end_;
  const double kClampedX = std::max(kX0, std::min(kX1, target_x.Value()));
  const double kTau = (kClampedX - kX0) / kSpan;
  const double kOneMinusTau = 1.0 - kTau;
  const double kOneMinusTauSq = kOneMinusTau * kOneMinusTau;
  const double kTauSq = kTau * kTau;
  const double kH00 = (1.0 + (kTwo * kTau)) * kOneMinusTauSq;
  const double kH10 = (kTau * kOneMinusTauSq) * kSpan;
  const double kH01 = kTauSq * (kThree - (kTwo * kTau));
  const double kH11 = (kTauSq * (kTau - 1.0)) * kSpan;
  return ToTrajectoryState(
      {kClampedX,
       HermiteScalar(s_prev.P().Y().Value(), d0.dy, s_curr.P().Y().Value(),
                     d1.dy, kH00, kH10, kH01, kH11),
       HermiteScalar(s_prev.P().Z().Value(), d0.dz, s_curr.P().Z().Value(),
                     d1.dz, kH00, kH10, kH01, kH11),
       HermiteScalar(s_prev.V().X().Value(), d0.dvx, s_curr.V().X().Value(),
                     d1.dvx, kH00, kH10, kH01, kH11),
       HermiteScalar(s_prev.V().Y().Value(), d0.dvy, s_curr.V().Y().Value(),
                     d1.dvy, kH00, kH10, kH01, kH11),
       HermiteScalar(s_prev.V().Z().Value(), d0.dvz, s_curr.V().Z().Value(),
                     d1.dvz, kH00, kH10, kH01, kH11),
       MonotoneHermiteTof(s_prev.TOF().Value(), d0.dtof, s_curr.TOF().Value(),
                          d1.dtof, kSpan, kH00, kH10, kH01, kH11)});
}

double LocalInvSpeedOfSound(const LobContext& ctx, const TrajectoryStateT& s,
                            DensityMode mode) noexcept {
  assert(ctx.speed_of_sound > 0.0);
  const double kInvSos = 1.0 / ctx.speed_of_sound;
  if (mode == DensityMode::kLapse) {
    return GetScaledInvSpeedOfSound(kInvSos, GetDimensionlessAltitude(ctx, s));
  }
  return kInvSos;
}

void SolveStep(const LobContext& ctx, TrajectoryStateT* ps,
               spline::CurveView* pcurve, FeetT target_x) {
  assert(ps != nullptr && pcurve != nullptr && ctx.speed_of_sound > 0.0);
  const double kInvSos = 1.0 / ctx.speed_of_sound;
  const FeetT kStep = ComputeStep(ctx, *ps, target_x);
  WindSampler wind(ctx);
  auto f = [&](FeetT, const TrajectoryStateT& s) {
    return DsDx(ctx, s, pcurve, &wind, kInvSos);
  };
  *ps = HeunStep(FeetT(0), *ps, kStep, f);
  const FpsT kVx = ps->V().X();
  if (kVx <= FpsT(0)) {
    ps->V(FpsT(0));
    return;
  }
}

void SolveStepELR(const LobContext& ctx, TrajectoryStateT* ps,
                  spline::CurveView* pcurve, FeetT target_x) {
  assert(ps != nullptr && pcurve != nullptr && ctx.speed_of_sound > 0.0);
  const double kInvSos = 1.0 / ctx.speed_of_sound;
  const FeetT kStep = ComputeStep(ctx, *ps, target_x);
  WindSampler wind(ctx);
  auto f = [&](FeetT, const TrajectoryStateT& s) {
    return DsDxELR(ctx, s, pcurve, &wind, kInvSos);
  };
  *ps = HeunStep(FeetT(0), *ps, kStep, f);
  const FpsT kVx = ps->V().X();
  if (kVx <= FpsT(0)) {
    ps->V(FpsT(0));
    return;
  }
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
