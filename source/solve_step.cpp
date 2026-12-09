// Copyright (c) 2025  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

#include "solve_step.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>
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
inline double GetDimensionlessAltitude(const LobContext& ctx,
                                       const TrajectoryStateT& s) noexcept {
  const double kGDotR =
      (s.P().X().Value() * ctx.gravity.x) + (s.P().Y().Value() * ctx.gravity.y);
  return -ctx.k_lapse * kGDotR;
}

inline double GetScaledDragCoeff(const LobContext& ctx, double u) noexcept {
  constexpr double kAlpha =
      (isa::kHydrostaticExponent - 1.0) / (2.0 * isa::kHydrostaticExponent);
  const double kDensityRatio = 1.0 - (u * (1.0 - (kAlpha * u)));
  return ctx.drag_coeff * kDensityRatio;
}

inline FpsT GetScaledSpeedOfSound(const LobContext& ctx, double u) noexcept {
  constexpr double kBeta = 1.0 / (2.0 * isa::kHydrostaticExponent);
  const double kSpeedOfSoundRatio = 1.0 - (kBeta * u);
  return FpsT(ctx.speed_of_sound * kSpeedOfSoundRatio);
}

inline double GetDtDx(FpsT vx) noexcept { return 1.0 / vx.Value(); }

inline MachT GetMach(const TrajectoryStateT& s, FpsT speed_of_sound) noexcept {
  return MachT(s.V().Magnitude(), speed_of_sound.Inverse());
}

inline double GetCd(spline::CurveView* pcurve, MachT mach,
                    double drag_coeff) noexcept {
  return pcurve->Eval(mach) * drag_coeff;
}

inline CartesianT<FeetT> GetDpDt(const TrajectoryStateT& s) noexcept {
  return {FeetT(s.V().X().Value()), FeetT(s.V().Y().Value()),
          FeetT(s.V().Z().Value())};
}

inline CartesianT<FpsT> GetDvDt(const LobContext& ctx,
                                const TrajectoryStateT& s,
                                const CartesianT<FpsT>& wind, double cd) {
  const FpsT kScalarVelocity = (s.V() - wind).Magnitude();
  const double kScale = -cd * kScalarVelocity.Value();
  CartesianT<FpsT> dv_dt = (s.V() - wind) * kScale;
  dv_dt.X(dv_dt.X() - s.V().Y() * ctx.coriolis.cos_l_sin_a -
          s.V().Z() * ctx.coriolis.sin_l);
  dv_dt.Y(dv_dt.Y() + s.V().X() * ctx.coriolis.cos_l_sin_a +
          s.V().Z() * ctx.coriolis.cos_l_cos_a);
  dv_dt.Z(dv_dt.Z() + s.V().X() * ctx.coriolis.sin_l -
          s.V().Y() * ctx.coriolis.cos_l_cos_a);
  dv_dt.X(dv_dt.X() + ctx.gravity.x);
  dv_dt.Y(dv_dt.Y() + ctx.gravity.y);
  return dv_dt;
}

inline TrajectoryStateT DsDxCore(const LobContext& ctx,
                                 const TrajectoryStateT& s,
                                 spline::CurveView* pcurve, double drag_coeff,
                                 FpsT speed_of_sound) {
  const FpsT kVx = s.V().X();
  if (kVx <= FpsT(0)) {
    return {CartesianT<FeetT>(FeetT(0)), CartesianT<FpsT>(FpsT(0))};
  }
  const double kDtDx = GetDtDx(kVx);
  const CartesianT<FpsT> kWind = GetWind(ctx, s);
  const MachT kMach = GetMach(s, speed_of_sound);
  const double kCd = GetCd(pcurve, kMach, drag_coeff);
  const CartesianT<FeetT> kDpDt = GetDpDt(s);
  const CartesianT<FpsT> kDvDt = GetDvDt(ctx, s, kWind, kCd);
  return TrajectoryStateT{kDpDt * kDtDx, kDvDt * kDtDx, SecT(kDtDx)};
}

TrajectoryStateT DsDx(const LobContext& ctx, const TrajectoryStateT& s,
                      spline::CurveView* pcurve) {
  return DsDxCore(ctx, s, pcurve, ctx.drag_coeff, FpsT(ctx.speed_of_sound));
}

TrajectoryStateT DsDxELR(const LobContext& ctx, const TrajectoryStateT& s,
                         spline::CurveView* pcurve) {
  const double kU = GetDimensionlessAltitude(ctx, s);
  const double kScaledDragCoeff = GetScaledDragCoeff(ctx, kU);
  const FpsT kScaledSpeedOfSound = GetScaledSpeedOfSound(ctx, kU);
  return DsDxCore(ctx, s, pcurve, kScaledDragCoeff, kScaledSpeedOfSound);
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

struct State6 {
  double x;
  double y;
  double z;
  double vx;
  double vy;
  double vz;
  double tof;
};

inline TrajectoryStateT ToTrajectoryState(const State6& st) noexcept {
  return {CartesianT<FeetT>(FeetT(st.x), FeetT(st.y), FeetT(st.z)),
          CartesianT<FpsT>(FpsT(st.vx), FpsT(st.vy), FpsT(st.vz)),
          SecT(st.tof)};
}

template <typename DerivT>
inline DerivT DsDxCore6(const LobContext& ctx, const TrajectoryStateT& s,
                        spline::CurveView* pcurve, double drag_coeff,
                        FpsT speed_of_sound) noexcept {
  const FpsT kVx = s.V().X();
  if (kVx <= FpsT(0)) {
    return DerivT{};
  }
  const double kDtDx = 1.0 / kVx.Value();
  const CartesianT<FpsT> kWind = GetWind(ctx, s);
  const MachT kMach = GetMach(s, speed_of_sound);
  const double kCd = GetCd(pcurve, kMach, drag_coeff);
  const CartesianT<FpsT> kDvDt = GetDvDt(ctx, s, kWind, kCd);
  return DerivT{s.V().Y().Value() * kDtDx, s.V().Z().Value() * kDtDx,
                kDvDt.X().Value() * kDtDx, kDvDt.Y().Value() * kDtDx,
                kDvDt.Z().Value() * kDtDx, kDtDx};
}

template <typename DerivT>
inline DerivT DsDx6(const LobContext& ctx, const TrajectoryStateT& s,
                    spline::CurveView* pcurve) noexcept {
  return DsDxCore6<DerivT>(ctx, s, pcurve, ctx.drag_coeff,
                           FpsT(ctx.speed_of_sound));
}

template <typename DerivT>
inline DerivT DsDxELR6(const LobContext& ctx, const TrajectoryStateT& s,
                       spline::CurveView* pcurve) noexcept {
  const double kU = GetDimensionlessAltitude(ctx, s);
  const double kScaledDragCoeff = GetScaledDragCoeff(ctx, kU);
  const FpsT kScaledSpeedOfSound = GetScaledSpeedOfSound(ctx, kU);
  return DsDxCore6<DerivT>(ctx, s, pcurve, kScaledDragCoeff,
                           kScaledSpeedOfSound);
}

template <typename DerivT, typename RhsFn>
inline State6 StepRk4FromK1(const TrajectoryStateT& s0, const DerivT& k1,
                            double h, const RhsFn& rhs) noexcept {
  constexpr double kHalf = 0.5;
  constexpr double kSixth = 1.0 / 6.0;
  constexpr double kTwo = 2.0;
  const double kHalfH = h * kHalf;
  const double kQ = h * kSixth;

  const double kX0 = s0.P().X().Value();
  const double kY0 = s0.P().Y().Value();
  const double kZ0 = s0.P().Z().Value();
  const double kVx0 = s0.V().X().Value();
  const double kVy0 = s0.V().Y().Value();
  const double kVz0 = s0.V().Z().Value();
  const double kTof0 = s0.TOF().Value();

  const auto kAdvance = [&](const DerivT& d, double step) noexcept {
    return ToTrajectoryState({kX0 + step, kY0 + (d.dy * step),
                              kZ0 + (d.dz * step), kVx0 + (d.dvx * step),
                              kVy0 + (d.dvy * step), kVz0 + (d.dvz * step),
                              kTof0 + (d.dtof * step)});
  };

  const DerivT k2 = rhs(kAdvance(k1, kHalfH));
  const DerivT k3 = rhs(kAdvance(k2, kHalfH));
  const DerivT k4 = rhs(kAdvance(k3, h));

  return State6{
      kX0 + h,
      kY0 + ((((k1.dy + (k2.dy * kTwo)) + (k3.dy * kTwo)) + k4.dy) * kQ),
      kZ0 + ((((k1.dz + (k2.dz * kTwo)) + (k3.dz * kTwo)) + k4.dz) * kQ),
      kVx0 + ((((k1.dvx + (k2.dvx * kTwo)) + (k3.dvx * kTwo)) + k4.dvx) * kQ),
      kVy0 + ((((k1.dvy + (k2.dvy * kTwo)) + (k3.dvy * kTwo)) + k4.dvy) * kQ),
      kVz0 + ((((k1.dvz + (k2.dvz * kTwo)) + (k3.dvz * kTwo)) + k4.dvz) * kQ),
      kTof0 +
          ((((k1.dtof + (k2.dtof * kTwo)) + (k3.dtof * kTwo)) + k4.dtof) * kQ)};
}

inline double HermiteScalar(double y0, double f0, double y1, double f1,
                            double h00, double h10, double h01,
                            double h11) noexcept {
  return (((y0 * h00) + (f0 * h10)) + (y1 * h01)) + (f1 * h11);
}
constexpr double kAb3CurrWeight = 23.0 / 12.0;
constexpr double kAb3Prev1Weight = -16.0 / 12.0;
constexpr double kAb3Prev2Weight = 5.0 / 12.0;
}  // namespace

TrajectoryStepper::TrajectoryStepper(const LobContext& ctx,
                                     DensityMode mode) noexcept
    : pctx_(&ctx),
      curve_(spline::kKnots.data(), &ctx.drags[0]),
      step_size_ft_(ResolveStepSize(ctx).Value()),
      w0_(step_size_ft_ * kAb3CurrWeight),
      w1_(step_size_ft_ * kAb3Prev1Weight),
      w2_(step_size_ft_ * kAb3Prev2Weight),
      mode_(mode) {}

void TrajectoryStepper::StepStartup(TrajectoryStateT* ps, const Deriv6& d0) {
  State6 next{};
  if (mode_ == DensityMode::kLapse) {
    next = StepRk4FromK1(*ps, d0, step_size_ft_,
                         [&](const TrajectoryStateT& s) noexcept {
                           return DsDxELR6<Deriv6>(*pctx_, s, &curve_);
                         });
  } else {
    next = StepRk4FromK1(*ps, d0, step_size_ft_,
                         [&](const TrajectoryStateT& s) noexcept {
                           return DsDx6<Deriv6>(*pctx_, s, &curve_);
                         });
  }
  hist_.at(static_cast<size_t>(stage_)) = d0;
  hist_idx_ = static_cast<uint8_t>(stage_ ^ 1U);
  ++stage_;
  if (next.vx <= 0.0) {
    next.vx = 0.0;
    next.vy = 0.0;
    next.vz = 0.0;
  }
  *ps = ToTrajectoryState(next);
}

template <typename RhsFn>
inline void TrajectoryStepper::StepImpl(TrajectoryStateT* ps,
                                        const RhsFn& rhs) {
  constexpr uint8_t kSteadyStage = 2U;
  const Deriv6 kD0 = has_cached_end_ ? cached_end_ : rhs(*ps);
  has_cached_end_ = false;

  if (stage_ < kSteadyStage) {
    StepStartup(ps, kD0);
    return;
  }

  const Deriv6& d1 = hist_.at(static_cast<size_t>(hist_idx_ ^ 1U));
  const Deriv6& d2 = hist_.at(static_cast<size_t>(hist_idx_));
  State6 next{};
  next.x = ps->P().X().Value() + step_size_ft_;
  next.y =
      ps->P().Y().Value() + (((kD0.dy * w0_) + (d1.dy * w1_)) + (d2.dy * w2_));
  next.z =
      ps->P().Z().Value() + (((kD0.dz * w0_) + (d1.dz * w1_)) + (d2.dz * w2_));
  next.vx = ps->V().X().Value() +
            (((kD0.dvx * w0_) + (d1.dvx * w1_)) + (d2.dvx * w2_));
  next.vy = ps->V().Y().Value() +
            (((kD0.dvy * w0_) + (d1.dvy * w1_)) + (d2.dvy * w2_));
  next.vz = ps->V().Z().Value() +
            (((kD0.dvz * w0_) + (d1.dvz * w1_)) + (d2.dvz * w2_));
  next.tof = ps->TOF().Value() +
             (((kD0.dtof * w0_) + (d1.dtof * w1_)) + (d2.dtof * w2_));
  hist_.at(static_cast<size_t>(hist_idx_)) = kD0;
  hist_idx_ = static_cast<uint8_t>(hist_idx_ ^ 1U);

  if (next.vx <= 0.0) {
    next.vx = 0.0;
    next.vy = 0.0;
    next.vz = 0.0;
  }
  *ps = ToTrajectoryState(next);
}

void TrajectoryStepper::Step(TrajectoryStateT* ps) {
  assert(ps != nullptr);
  if (mode_ == DensityMode::kLapse) {
    StepImpl(ps, [&](const TrajectoryStateT& s) noexcept {
      return DsDxELR6<Deriv6>(*pctx_, s, &curve_);
    });
    return;
  }
  StepImpl(ps, [&](const TrajectoryStateT& s) noexcept {
    return DsDx6<Deriv6>(*pctx_, s, &curve_);
  });
}

TrajectoryStateT TrajectoryStepper::InterpolateAt(
    const TrajectoryStateT& s_prev, const TrajectoryStateT& s_curr,
    FeetT target_x) {
  constexpr double kSnapTolFt = 1e-9;
  constexpr double kTwo = 2.0;
  constexpr double kThree = 3.0;
  const double kX0 = s_prev.P().X().Value();
  const double kX1 = s_curr.P().X().Value();
  const double kSpan = kX1 - kX0;
  if (!(kSpan > 0.0) || std::abs(target_x.Value() - kX1) <= kSnapTolFt) {
    return s_curr;
  }
  if (std::abs(target_x.Value() - kX0) <= kSnapTolFt) {
    return s_prev;
  }
  if (!has_cached_end_) {
    cached_end_ = mode_ == DensityMode::kLapse
                      ? DsDxELR6<Deriv6>(*pctx_, s_curr, &curve_)
                      : DsDx6<Deriv6>(*pctx_, s_curr, &curve_);
    has_cached_end_ = true;
  }
  const Deriv6& d0 = hist_.at(static_cast<size_t>(hist_idx_ ^ 1U));
  const Deriv6& d1 = cached_end_;
  const double kTau =
      std::max(0.0, std::min(1.0, (target_x.Value() - kX0) / kSpan));
  const double kOneMinusTau = 1.0 - kTau;
  const double kOneMinusTauSq = kOneMinusTau * kOneMinusTau;
  const double kTauSq = kTau * kTau;
  const double kH00 = (1.0 + (kTwo * kTau)) * kOneMinusTauSq;
  const double kH10 = (kTau * kOneMinusTauSq) * kSpan;
  const double kH01 = kTauSq * (kThree - (kTwo * kTau));
  const double kH11 = (kTauSq * (kTau - 1.0)) * kSpan;
  return ToTrajectoryState(
      {target_x.Value(),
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
       HermiteScalar(s_prev.TOF().Value(), d0.dtof, s_curr.TOF().Value(),
                     d1.dtof, kH00, kH10, kH01, kH11)});
}

void SolveStep(const LobContext& ctx, TrajectoryStateT* ps,
               spline::CurveView* pcurve, FeetT target_x) {
  assert(ps != nullptr && pcurve != nullptr);
  const FeetT kStep = ComputeStep(ctx, *ps, target_x);
  auto f = [&](FeetT, const TrajectoryStateT& s) {
    return DsDx(ctx, s, pcurve);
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
  assert(ps != nullptr && pcurve != nullptr);
  const FeetT kStep = ComputeStep(ctx, *ps, target_x);
  auto f = [&](FeetT, const TrajectoryStateT& s) {
    return DsDxELR(ctx, s, pcurve);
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
