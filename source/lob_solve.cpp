// Copyright (c) 2025  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

#include <algorithm>
#include <array>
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
#include "splines.hpp"

namespace lob {
namespace {

LobOutput OutputAtState(const TrajectoryStateT& s, double mass,
                        const SightAnchor& anchor) {
  const FpsT kVelocity = s.V().Magnitude();
  const FtLbsT kEnergy = CalculateKineticEnergy(kVelocity, SlugT(LbsT(mass)));
  LobOutput out{};
  out.range = s.P().X().U32();
  out.velocity = kVelocity.U16();
  out.energy = kEnergy.U32();
  out.elevation = InchT(s.P().Y() - anchor.y).Value();
  out.deflection = InchT(s.P().Z() - anchor.z).Value();
  out.time_of_flight = s.TOF().Value();
  return out;
}

void ApplyGyroscopicSpinDrift(const LobContext& ctx, LobOutput* pouts,
                              size_t size) {
  assert(pouts != nullptr);
  const double kThresholdInches = InchT(FeetT(-ctx.optic_height)).Value();

  if (!std::isnan(ctx.spindrift_factor)) {
    for (size_t i = 0; i < size; i++) {
      if (pouts[i].elevation < kThresholdInches) {
        const double kD =
            ctx.spindrift_factor * (kThresholdInches - pouts[i].elevation);
        pouts[i].deflection += kD;
      }
    }
    return;
  }
  if (HasGyroscopicSpin(ctx.stability_factor)) {
    for (size_t i = 0; i < size; i++) {
      pouts[i].deflection +=
          litz::CalculateGyroscopicSpinDrift(ctx.stability_factor,
                                             SecT(pouts[i].time_of_flight))
              .Value();
    }
  }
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
                              double hi_x) {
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
  LobOutput out = OutputAtState(terminal, ctx.mass, anchor);
  out.range = std::max(out.range, min_range_ft);
  return out;
}

struct SolveResult {
  size_t count{0};
  size_t reached{0};
};

inline bool TryFinishAtLaunch(const LobContext& ctx, const TrajectoryStateT& s,
                              const SightAnchor& anchor, uint32_t range0,
                              LobOutput* pouts, size_t size,
                              SolveResult* presult) {
  size_t index = 0;
  size_t reached = 0;
  if (range0 == 0U) {
    pouts[0] = OutputAtState(s, ctx.mass, anchor);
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
      pouts[0] = OutputAtState(s, ctx.mass, anchor);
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
  if (TryFinishAtLaunch(ctx, s, kAnchor, pranges[0], pouts, size, &result)) {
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
      pouts[result.count] = OutputAtState(kAtRange, ctx.mass, kAnchor);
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
                              kAnchor, kMinRangeFt, term_hi_x);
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
      pctx->error != kLobErrorNone || pctx->velocity == 0 ||
      pctx->speed_of_sound <= 0.0 || MoaT(pctx->zero_angle).IsNaN()) {
    return {};
  }
  for (size_t i = 1; i < size; i++) {
    if (pranges[i] <= pranges[i - 1]) {
      return {};
    }
  }
  return SolveRanges(*pctx, pranges, pouts, size, mode);
}

constexpr size_t kMinSparseElrRows = 5U;
constexpr size_t kMaxSparseElrKnots = 33U;
constexpr size_t kHermiteCoefs = 4U;
constexpr double kMaxMidpointDeltaErrorMoa = 0.005;

bool SolveElrAtRange(const LobContext& ctx, double range_ft,
                     double cheap_elevation, double seed_delta,
                     double* out_elr_elevation, double* out_delta) {
  const RadiansT kCheapSeed = RadiansT(MoaT(ctx.zero_angle + cheap_elevation));
  const RadiansT kRawSeed =
      RadiansT(MoaT(ctx.zero_angle + cheap_elevation + seed_delta));
  const RadiansT kSeed =
      std::max(constant::kMinAngle, std::min(constant::kMaxAngle, kRawSeed));
  MoaT theta = SolveAngleELR(ctx, FeetT(range_ft), FeetT(0.0), kSeed);
  if (theta.IsNaN() && std::abs(seed_delta) > 0.0) {
    theta = SolveAngleELR(ctx, FeetT(range_ft), FeetT(0.0), kCheapSeed);
  }
  if (theta.IsNaN()) {
    return false;
  }
  const double kElrElevation = (theta - MoaT(ctx.zero_angle)).Value();
  *out_elr_elevation = kElrElevation;
  *out_delta = kElrElevation - cheap_elevation;
  return true;
}

size_t RunSequentialElr(const LobContext& ctx, LobOutput* pouts,
                        size_t start_index, size_t count,
                        const detail::DeltaContinuation& initial) {
  detail::DeltaContinuation continuation = initial;
  for (size_t i = start_index; i < count; ++i) {
    const auto kRangeFt = static_cast<double>(pouts[i].range);
    const double kCheapElevation = pouts[i].elevation;
    const double kPredictedDelta = continuation.Predict(kRangeFt);
    double elr_elevation = 0.0;
    double delta = 0.0;
    if (!SolveElrAtRange(ctx, kRangeFt, kCheapElevation, kPredictedDelta,
                         &elr_elevation, &delta)) {
      return i;
    }
    pouts[i].elevation = elr_elevation;
    continuation.Record(kRangeFt, delta);
  }
  return count;
}

bool HasWindNodeBetween(const LobContext& ctx, double lo_ft,
                        double hi_ft) noexcept {
  if (ctx.wind_count <= 1U) {
    return false;
  }
  const LobWindNode* pnodes = &ctx.wind_nodes[0];
  const size_t kLimit = std::min<size_t>(ctx.wind_count, LOB_WIND_POINTS);
  for (size_t i = 0U; i < kLimit; ++i) {
    const auto kNodeRangeFt = static_cast<double>(pnodes[i].range_ft);
    if (kNodeRangeFt > lo_ft && kNodeRangeFt < hi_ft) {
      return true;
    }
  }
  return false;
}

struct RangeInterval {
  size_t lo_row{0U};
  size_t hi_row{0U};
};

class SparseElrKnots {
 public:
  void Init(size_t first_row, double first_range_ft, double first_delta,
            double first_elr_elev) noexcept {
    ranges_.at(0U) = 0.0;
    deltas_.at(0U) = 0.0;
    rows_.at(0U) = 0U;
    elr_elevs_.at(0U) = 0.0;
    ranges_.at(1U) = first_range_ft;
    deltas_.at(1U) = first_delta;
    rows_.at(1U) = first_row;
    elr_elevs_.at(1U) = first_elr_elev;
    count_ = 2U;
  }

  bool IsFull() const noexcept { return count_ >= kMaxSparseElrKnots; }

  void Insert(size_t row, double range_ft, double delta,
              double elr_elev) noexcept {
    assert(count_ < kMaxSparseElrKnots && range_ft > 0.0);
    size_t pos = count_;
    while (range_ft < ranges_.at(pos - 1U)) {
      rows_.at(pos) = rows_.at(pos - 1U);
      ranges_.at(pos) = ranges_.at(pos - 1U);
      deltas_.at(pos) = deltas_.at(pos - 1U);
      elr_elevs_.at(pos) = elr_elevs_.at(pos - 1U);
      --pos;
      assert(pos > 0U);
    }
    rows_.at(pos) = row;
    ranges_.at(pos) = range_ft;
    deltas_.at(pos) = delta;
    elr_elevs_.at(pos) = elr_elev;
    ++count_;
  }

  double EvalDelta(double range_ft) const noexcept {
    const size_t kSeg =
        spline::detail::FindInterval(ranges_.data(), count_, range_ft);
    std::array<double, kHermiteCoefs> coefs{};
    ComputeSegmentCoefs(kSeg, &coefs);
    return spline::detail::PolyVal(coefs.data(), range_ft - ranges_.at(kSeg));
  }

  void ApplyToOutputs(LobOutput* pouts, size_t last_row) const noexcept {
    for (size_t seg = 1U; seg + 1U < count_; ++seg) {
      std::array<double, kHermiteCoefs> coefs{};
      ComputeSegmentCoefs(seg, &coefs);
      const size_t kStartRow = rows_.at(seg);
      const size_t kEndRow = rows_.at(seg + 1U);
      pouts[kStartRow].elevation = elr_elevs_.at(seg);
      const double kX0 = ranges_.at(seg);
      for (size_t row = kStartRow + 1U; row < kEndRow; ++row) {
        const double kT = static_cast<double>(pouts[row].range) - kX0;
        pouts[row].elevation += spline::detail::PolyVal(coefs.data(), kT);
      }
    }
    pouts[last_row].elevation = elr_elevs_.at(count_ - 1U);
  }

 private:
  void ComputeSegmentCoefs(
      size_t seg, std::array<double, kHermiteCoefs>* pcoefs) const noexcept {
    const double kM0 =
        spline::detail::Tangent(ranges_.data(), deltas_.data(), count_, seg);
    const double kM1 = spline::detail::Tangent(ranges_.data(), deltas_.data(),
                                               count_, seg + 1U);
    spline::detail::Hermite(ranges_.at(seg), ranges_.at(seg + 1U),
                            deltas_.at(seg), deltas_.at(seg + 1U), kM0, kM1,
                            pcoefs->data());
  }

  std::array<double, kMaxSparseElrKnots> ranges_{};
  std::array<double, kMaxSparseElrKnots> deltas_{};
  std::array<size_t, kMaxSparseElrKnots> rows_{};
  std::array<double, kMaxSparseElrKnots> elr_elevs_{};
  size_t count_{0U};
};

size_t RunSparseElr(const LobContext& ctx, LobOutput* pouts, size_t first_nz,
                    size_t count, double first_elr_elev, double first_delta,
                    const detail::DeltaContinuation& initial_continuation) {
  const size_t kLastNz = count - 1U;
  const auto kFirstRangeFt = static_cast<double>(pouts[first_nz].range);
  const auto kLastRangeFt = static_cast<double>(pouts[kLastNz].range);
  const double kLastPredDelta = initial_continuation.Predict(kLastRangeFt);
  double last_elr_elev = 0.0;
  double last_delta = 0.0;
  if (!SolveElrAtRange(ctx, kLastRangeFt, pouts[kLastNz].elevation,
                       kLastPredDelta, &last_elr_elev, &last_delta)) {
    return RunSequentialElr(ctx, pouts, first_nz + 1U, count,
                            initial_continuation);
  }

  SparseElrKnots knots;
  knots.Init(first_nz, kFirstRangeFt, first_delta, first_elr_elev);
  knots.Insert(kLastNz, kLastRangeFt, last_delta, last_elr_elev);

  std::array<RangeInterval, kMaxSparseElrKnots> stack{};
  size_t stack_size = 0U;
  stack.at(stack_size++) = {first_nz, kLastNz};

  while (stack_size > 0U && !knots.IsFull()) {
    const RangeInterval kSpan = stack.at(--stack_size);
    const size_t kMid = kSpan.lo_row + ((kSpan.hi_row - kSpan.lo_row) / 2U);
    const auto kMidRangeFt = static_cast<double>(pouts[kMid].range);
    const double kPredDelta = knots.EvalDelta(kMidRangeFt);
    double mid_elr_elev = 0.0;
    double mid_delta = 0.0;
    // Endpoints first_nz and kLastNz already reached ELR target range, so
    // any intermediate range kMid < kLastNz is strictly reachable.
    const bool kSolvedMid =
        SolveElrAtRange(ctx, kMidRangeFt, pouts[kMid].elevation, kPredDelta,
                        &mid_elr_elev, &mid_delta);
    assert(kSolvedMid);
    (void)kSolvedMid;
    knots.Insert(kMid, kMidRangeFt, mid_delta, mid_elr_elev);
    const auto kLoRangeFt = static_cast<double>(pouts[kSpan.lo_row].range);
    const auto kHiRangeFt = static_cast<double>(pouts[kSpan.hi_row].range);
    const bool kNeedsSplit =
        std::abs(mid_delta - kPredDelta) > kMaxMidpointDeltaErrorMoa ||
        HasWindNodeBetween(ctx, kLoRangeFt, kHiRangeFt);
    if (kNeedsSplit) {
      if (kMid - kSpan.lo_row >= 2U) {
        assert(stack_size < stack.size());
        stack.at(stack_size++) = {kSpan.lo_row, kMid};
      }
      if (kSpan.hi_row - kMid >= 2U) {
        assert(stack_size < stack.size());
        stack.at(stack_size++) = {kMid, kSpan.hi_row};
      }
    }
  }

  knots.ApplyToOutputs(pouts, kLastNz);
  return count;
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
  if (kCheapSolves == 0U) {
    return 0U;
  }
  const size_t kFirstNz = pouts[0].range == 0U ? 1U : 0U;
  if (kFirstNz >= kCheapSolves) {
    return kCheapSolves;
  }
  const auto kFirstRangeFt = static_cast<double>(pouts[kFirstNz].range);
  double first_elr_elev = 0.0;
  double first_delta = 0.0;
  if (!SolveElrAtRange(*pctx, kFirstRangeFt, pouts[kFirstNz].elevation, 0.0,
                       &first_elr_elev, &first_delta)) {
    return kFirstNz;
  }
  pouts[kFirstNz].elevation = first_elr_elev;
  detail::DeltaContinuation continuation;
  continuation.Record(kFirstRangeFt, first_delta);
  if (kCheapSolves - kFirstNz < kMinSparseElrRows) {
    return RunSequentialElr(*pctx, pouts, kFirstNz + 1U, kCheapSolves,
                            continuation);
  }
  return RunSparseElr(*pctx, pouts, kFirstNz, kCheapSolves, first_elr_elev,
                      first_delta, continuation);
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
