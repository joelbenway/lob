// Copyright (c) 2025  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "calc.hpp"
#include "cartesian.hpp"
#include "eng_units.hpp"
#include "helpers.hpp"
#include "litz.hpp"
#include "lob/lob.h"
#include "ode.hpp"
#include "solve_angle.hpp"
#include "solve_step.hpp"

namespace lob {
namespace {

LobOutput OutputAtState(const TrajectoryStateT& s, const LobContext& ctx,
                        const SightAnchor& anchor, DensityMode mode) {
  const FpsT kVelocity(std::hypot(
      std::hypot(s.V().X().Value(), s.V().Y().Value()), s.V().Z().Value()));
  const FtLbsT kEnergy =
      CalculateKineticEnergy(kVelocity, SlugT(LbsT(ctx.mass)));
  const double kLocalInvSos = LocalInvSpeedOfSound(ctx, s, mode);
  LobOutput out{};
  out.range = s.P().X().U32();
  out.velocity = kVelocity.Value();
  out.energy = kEnergy.U32();
  out.elevation = InchT(s.P().Y() - anchor.y).Value();
  out.deflection = InchT(s.P().Z() - anchor.z).Value();
  out.time_of_flight = s.TOF().Value();
  out.mach = kVelocity.Value() * kLocalInvSos;
  return out;
}

void AddGyroscopicSpinDriftIn(const LobContext& ctx, double drop_below_bore_in,
                              double tof_s, double* pdeflection_in) {
  assert(pdeflection_in != nullptr);
  if (!std::isnan(ctx.spindrift_factor)) {
    if (drop_below_bore_in > 0.0) {
      *pdeflection_in += ctx.spindrift_factor * drop_below_bore_in;
    }
    return;
  }
  if (HasGyroscopicSpin(ctx.stability_factor)) {
    *pdeflection_in +=
        litz::CalculateGyroscopicSpinDrift(ctx.stability_factor, SecT(tof_s))
            .Value();
  }
}

double BoreHeightIn(double range_ft, double launch_theta_rad,
                    double azimuth_rad) {
  return InchT(FeetT(range_ft * std::tan(launch_theta_rad) /
                     std::cos(azimuth_rad)))
      .Value();
}

void ApplyGyroscopicSpinDrift(const LobContext& ctx, LobOutput* pouts,
                              size_t size) {
  assert(pouts != nullptr);
  const double kLaunchTheta =
      RadiansT(MoaT(ctx.zero_angle + ctx.aerodynamic_jump)).Value();
  const double kPhi = RadiansT(MoaT(ctx.zero_azimuth)).Value();
  const double kOpticHeightIn = InchT(FeetT(ctx.optic_height)).Value();
  for (size_t i = 0; i < size; i++) {
    const double kDropBelowBoreIn =
        BoreHeightIn(static_cast<double>(pouts[i].range), kLaunchTheta, kPhi) -
        kOpticHeightIn - pouts[i].elevation;
    AddGyroscopicSpinDriftIn(ctx, kDropBelowBoreIn, pouts[i].time_of_flight,
                             &pouts[i].deflection);
  }
}

void ApplyElrStateToInverseRow(const LobContext& ctx,
                               const TrajectoryStateT& state, MoaT theta,
                               double range_ft, LobOutput* pout) {
  assert(pout != nullptr);
  const SightAnchor kAnchor = GetSightAnchor(ctx);
  LobOutput elr_out = OutputAtState(state, ctx, kAnchor, DensityMode::kLapse);
  const double kLaunchTheta =
      (RadiansT(theta) + RadiansT(MoaT(ctx.aerodynamic_jump))).Value();
  const double kPhi = RadiansT(MoaT(ctx.zero_azimuth)).Value();
  const double kDropBelowBoreIn =
      BoreHeightIn(range_ft, kLaunchTheta, kPhi) - InchT(state.P().Y()).Value();
  AddGyroscopicSpinDriftIn(ctx, kDropBelowBoreIn, elr_out.time_of_flight,
                           &elr_out.deflection);
  pout->velocity = elr_out.velocity;
  pout->energy = elr_out.energy;
  pout->elevation = (theta - MoaT(ctx.zero_angle)).Value();
  pout->deflection = LobInchToMoa(-elr_out.deflection, range_ft);
  pout->time_of_flight = elr_out.time_of_flight;
  pout->mach = elr_out.mach;
}

size_t ConvertForwardToInverse(const LobContext& ctx, LobOutput* pouts,
                               size_t count) {
  assert(pouts != nullptr);
  const RadiansT kTheta = RadiansT(MoaT(ctx.zero_angle + ctx.aerodynamic_jump));
  for (size_t i = 0; i < count; i++) {
    if (pouts[i].range == 0) {
      pouts[i].elevation = 0.0;
      pouts[i].deflection = 0.0;
      continue;
    }
    // Reached rows come straight from the forward pass, whose outputs are
    // finite by construction, so there is no fallible case to return here.
    // The assert keeps that invariant loud if the forward pass ever changes.
    assert(std::isfinite(pouts[i].elevation));
    assert(std::isfinite(pouts[i].deflection));
    const FeetT kRange = FeetT(pouts[i].range);
    const FeetT kElevation = FeetT(InchT(pouts[i].elevation));
    pouts[i].elevation =
        MoaT(FastInverseAngle(kTheta, kElevation, kRange) - kTheta).Value();
    pouts[i].deflection = LobInchToMoa(-pouts[i].deflection, kRange.Value());
  }
  return count;
}

constexpr double kSteepDropRatio = 3.0;

bool IsSteepDropOrStalled(const TrajectoryStateT& s) noexcept {
  return !(s.V().X() > FpsT(0)) ||
         !(std::abs(s.V().Y().Value()) <= s.V().X().Value() * kSteepDropRatio);
}

bool IsTerminalAtLaunch(const TrajectoryStateT& s, const LobContext& ctx,
                        FpsT launch_speed, FpsT minimum_speed) noexcept {
  return launch_speed <= minimum_speed || s.TOF() >= SecT(ctx.max_time) ||
         IsSteepDropOrStalled(s);
}

bool IsPastTermination(const TrajectoryStateT& s, const LobContext& ctx,
                       double min_speed_sq) noexcept {
  return s.TOF() > SecT(ctx.max_time) ||
         s.V().MagnitudeSquared() < min_speed_sq || IsSteepDropOrStalled(s);
}

struct TerminationFlags {
  bool max_time{false};
  bool min_speed{false};
  bool steep_drop{false};
};

bool IsTerminalStep(const TrajectoryStateT& s, const LobContext& ctx,
                    double min_speed_sq) noexcept {
  return s.TOF() >= SecT(ctx.max_time) ||
         s.V().MagnitudeSquared() <= min_speed_sq || IsSteepDropOrStalled(s);
}

TerminationFlags CheckTermination(const TrajectoryStateT& s_now,
                                  const LobContext& ctx,
                                  double min_speed_sq) noexcept {
  return {
      s_now.TOF() >= SecT(ctx.max_time),
      s_now.V().MagnitudeSquared() <= min_speed_sq,
      IsSteepDropOrStalled(s_now),
  };
}

template <typename Pred>
TrajectoryStateT BisectDenseCrossing(TrajectoryStepper* pstepper,
                                     const TrajectoryStateT& s_prev,
                                     const TrajectoryStateT& s_now, double lo_x,
                                     double hi_x, Pred past_threshold) {
  constexpr size_t kBisectionIterations = 32U;
  constexpr double kHalf = 0.5;
  double lo = lo_x;
  double hi = hi_x;
  for (size_t i = 0U; i < kBisectionIterations; ++i) {
    const double kMid = lo + ((hi - lo) * kHalf);
    const TrajectoryStateT kState =
        pstepper->InterpolateAt(s_prev, s_now, FeetT(kMid));
    if (past_threshold(kState)) {
      hi = kMid;
    } else {
      lo = kMid;
    }
  }
  return pstepper->InterpolateAt(s_prev, s_now, FeetT(hi));
}

LobOutput BuildTerminalOutput(TrajectoryStepper* pstepper,
                              const TrajectoryStateT& s_prev,
                              const TrajectoryStateT& s_now,
                              const LobContext& ctx, double min_speed_sq,
                              const TerminationFlags& flags,
                              const SightAnchor& anchor, uint32_t min_range_ft,
                              double hi_x, DensityMode mode) {
  const double kLoX =
      std::max(s_prev.P().X().Value(), static_cast<double>(min_range_ft));
  TrajectoryStateT terminal = s_now;
  bool found = false;
  auto update_earliest = [&](const TrajectoryStateT& candidate) noexcept {
    if (!found || candidate.P().X() < terminal.P().X()) {
      terminal = candidate;
      found = true;
    }
  };
  if (flags.max_time) {
    update_earliest(BisectDenseCrossing(pstepper, s_prev, s_now, kLoX, hi_x,
                                        [&](const TrajectoryStateT& state) {
                                          return state.TOF() >=
                                                 SecT(ctx.max_time);
                                        }));
  }
  if (flags.min_speed) {
    update_earliest(BisectDenseCrossing(pstepper, s_prev, s_now, kLoX, hi_x,
                                        [&](const TrajectoryStateT& state) {
                                          return state.V().MagnitudeSquared() <=
                                                 min_speed_sq;
                                        }));
  }
  if (flags.steep_drop) {
    update_earliest(BisectDenseCrossing(pstepper, s_prev, s_now, kLoX, hi_x,
                                        [](const TrajectoryStateT& state) {
                                          return IsSteepDropOrStalled(state);
                                        }));
  }
  LobOutput out = OutputAtState(terminal, ctx, anchor, mode);
  out.range = std::max(out.range, min_range_ft);
  return out;
}

struct SolveResult {
  size_t count{0};
  size_t reached{0};
};

inline bool TryFinishAtLaunch(const LobContext& ctx, const TrajectoryStateT& s,
                              const SightAnchor& anchor, uint32_t range0,
                              LobOutput* pouts, size_t size, DensityMode mode,
                              SolveResult* presult) {
  size_t index = 0;
  size_t reached = 0;
  if (range0 == 0U) {
    pouts[0] = OutputAtState(s, ctx, anchor, mode);
    index = 1;
    reached = 1;
    if (index >= size) {
      *presult = {index, reached};
      return true;
    }
  }

  // Stop without stepping if any termination threshold is already satisfied at
  // launch; emit the launch state only when range 0 was not already recorded.
  if (IsTerminalAtLaunch(s, ctx, FpsT(ctx.velocity), FpsT(ctx.minimum_speed))) {
    if (index == 0) {
      pouts[0] = OutputAtState(s, ctx, anchor, mode);
      index = 1;
    }
    *presult = {index, reached};
    return true;
  }

  *presult = {index, reached};
  return false;
}

SolveResult SolveRanges(const LobContext& ctx, const uint32_t* pranges,
                        LobOutput* pouts, size_t size, DensityMode mode) {
  const FpsT kMinimumSpeed(ctx.minimum_speed);
  const SightAnchor kAnchor = GetSightAnchor(ctx);
  const double kTheta =
      RadiansT(MoaT(ctx.zero_angle + ctx.aerodynamic_jump)).Value();
  const double kPhi = RadiansT(MoaT(ctx.zero_azimuth)).Value();
  const FpsT kV = FpsT(ctx.velocity);

  TrajectoryStateT s(CartesianT<FeetT>(FeetT(0.0)),
                     CartesianT<FpsT>(kV * std::cos(kTheta) * std::cos(kPhi),
                                      kV * std::sin(kTheta),
                                      kV * std::cos(kTheta) * std::sin(kPhi)));
  SolveResult result{};
  if (TryFinishAtLaunch(ctx, s, kAnchor, pranges[0], pouts, size, mode,
                        &result)) {
    ApplyGyroscopicSpinDrift(ctx, pouts, result.count);
    return result;
  }

  assert(result.count < size);
  const double kMinSpeedSq = kMinimumSpeed.Value() * kMinimumSpeed.Value();
  FeetT next_range(pranges[result.count]);
  TrajectoryStepper stepper(ctx, mode);
  TrajectoryStateT alt_term_state;

  for (size_t step_count = 0U; step_count < constant::kMaxSolverSteps;
       ++step_count) {
    const TrajectoryStateT kS = s;

    stepper.Step(&s);

    bool term_now = IsTerminalStep(s, ctx, kMinSpeedSq);
    const TrajectoryStateT* pterm_state = &s;
    double term_hi_x = s.P().X().Value();

    while (s.P().X() >= next_range) {
      const TrajectoryStateT kAtRange =
          stepper.InterpolateAt(kS, s, next_range);
      if (IsPastTermination(kAtRange, ctx, kMinSpeedSq)) {
        if (!term_now) {
          alt_term_state = kAtRange;
          pterm_state = &alt_term_state;
          term_now = true;
          term_hi_x = kAtRange.P().X().Value();
        }
        break;
      }
      pouts[result.count] = OutputAtState(kAtRange, ctx, kAnchor, mode);
      result.count++;
      result.reached = result.count;
      if (result.count >= size) {
        break;
      }
      next_range = FeetT(pranges[result.count]);
    }

    if (result.count >= size) {
      break;
    }

    if (term_now) {
      const uint32_t kMinRangeFt =
          result.count > 0 ? pouts[result.count - 1].range : 0U;
      const TerminationFlags kFlags =
          CheckTermination(*pterm_state, ctx, kMinSpeedSq);
      pouts[result.count] =
          BuildTerminalOutput(&stepper, kS, s, ctx, kMinSpeedSq, kFlags,
                              kAnchor, kMinRangeFt, term_hi_x, mode);
      result.count++;
      break;
    }
  }
  ApplyGyroscopicSpinDrift(ctx, pouts, result.count);
  return result;
}

SolveResult ValidateAndSolve(const LobContext* pctx, const uint32_t* pranges,
                             LobOutput* pouts, size_t size, DensityMode mode) {
  if (pctx == nullptr || pranges == nullptr || pouts == nullptr || size == 0 ||
      pctx->error != kLobErrorNone || !std::isfinite(pctx->velocity) ||
      pctx->velocity <= 0.0 || pctx->speed_of_sound <= 0.0 ||
      MoaT(pctx->zero_angle).IsNaN()) {
    return {};
  }
  for (size_t i = 1; i < size; i++) {
    if (pranges[i] <= pranges[i - 1]) {
      return {};
    }
  }
  return SolveRanges(*pctx, pranges, pouts, size, mode);
}

}  // namespace

}  // namespace lob

extern "C" {
using namespace lob;  // NOLINT(google-build-using-namespace)

size_t LobSolve(const LobContext* pctx, const uint32_t* pranges,
                LobOutput* pouts, size_t size) {
  return ValidateAndSolve(pctx, pranges, pouts, size, DensityMode::kFixed)
      .count;
}

size_t LobSolveELR(const LobContext* pctx, const uint32_t* pranges,
                   LobOutput* pouts, size_t size) {
  return ValidateAndSolve(pctx, pranges, pouts, size, DensityMode::kLapse)
      .count;
}

size_t LobSolveInverse(const LobContext* pctx, const uint32_t* pranges,
                       LobOutput* pouts, size_t size) {
  const SolveResult kFwd =
      ValidateAndSolve(pctx, pranges, pouts, size, DensityMode::kFixed);
  if (kFwd.reached == 0) {
    return 0;
  }
  return ConvertForwardToInverse(*pctx, pouts, kFwd.reached);
}

size_t LobSolveInverseELR(const LobContext* pctx, const uint32_t* pranges,
                          LobOutput* pouts, size_t size) {
  if (pctx == nullptr || pranges == nullptr || pouts == nullptr || size == 0 ||
      pctx->error != kLobErrorNone || MoaT(pctx->zero_angle).IsNaN()) {
    return 0;
  }
  const size_t kCheapSolves = LobSolveInverse(pctx, pranges, pouts, size);
  detail::DeltaContinuation continuation;
  for (size_t i = 0; i < kCheapSolves; i++) {
    if (pouts[i].range == 0) {
      continue;
    }
    // Seed combines the cheap geometric angle with extrapolated ELR delta(R)
    // from prior rows, then overwrites elevation and arrival fields from the
    // converged lapse-scaled ELR trajectory state.
    const auto kRangeFt = static_cast<double>(pouts[i].range);
    const double kCheapElevation = pouts[i].elevation;
    const double kPredictedDelta = continuation.Predict(kRangeFt);
    const RadiansT kCheapSeed =
        RadiansT(MoaT(pctx->zero_angle + kCheapElevation));
    const RadiansT kRawSeed =
        RadiansT(MoaT(pctx->zero_angle + kCheapElevation + kPredictedDelta));
    const RadiansT kSeed =
        std::max(constant::kMinAngle, std::min(constant::kMaxAngle, kRawSeed));
    TrajectoryStateT elr_state;
    MoaT theta = SolveAngleELRWithState(*pctx, FeetT(kRangeFt), FeetT(0.0),
                                        kSeed, &elr_state);
    if (theta.IsNaN() && std::abs(kPredictedDelta) > 0.0) {
      theta = SolveAngleELRWithState(*pctx, FeetT(kRangeFt), FeetT(0.0),
                                     kCheapSeed, &elr_state);
    }
    if (theta.IsNaN()) {
      return i;
    }
    ApplyElrStateToInverseRow(*pctx, elr_state, theta, kRangeFt, &pouts[i]);
    continuation.Record(kRangeFt, pouts[i].elevation - kCheapElevation);
  }
  return kCheapSolves;
}

}  // extern "C"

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
