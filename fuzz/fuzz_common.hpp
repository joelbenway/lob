// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>

#include "lob/lob.h"

namespace lob_fuzz {

/**
 * @brief Cursor-based fuzzer input decoder with zero-padding past EOF.
 */
class ByteReader {
 public:
  ByteReader(const uint8_t* data, size_t size) noexcept
      : data_(data), size_(data != nullptr ? size : 0U) {}

  size_t Remaining() const noexcept { return size_ - offset_; }

  uint8_t ReadU8() noexcept {
    uint8_t v = 0U;
    ReadBytes(&v, sizeof(v));
    return v;
  }

  uint16_t ReadU16() noexcept {
    uint16_t v = 0U;
    ReadBytes(&v, sizeof(v));
    return v;
  }

  uint64_t ReadU64() noexcept {
    uint64_t v = 0U;
    ReadBytes(&v, sizeof(v));
    return v;
  }

  bool ReadBool() noexcept { return (ReadU8() & 1U) != 0U; }

  double ReadDoubleInRange(double lo, double hi) noexcept {
    const uint32_t raw = ReadU32();
    const double t = static_cast<double>(raw) /
                     static_cast<double>(std::numeric_limits<uint32_t>::max());
    return lo + ((hi - lo) * t);
  }

  double ReadDouble() noexcept {
    const uint8_t mode = ReadU8() & 0x3U;
    switch (mode) {
      case 0U: {
        double v = 0.0;
        ReadBytes(&v, sizeof(v));
        return v;
      }
      case 1U:
        return ReadDoubleInRange(-1e4, 1e4);
      case 2U:
        return ReadDoubleInRange(0.0, 5000.0);
      default: {
        static const double kSpecial[] = {
            0.0,
            -0.0,
            std::numeric_limits<double>::quiet_NaN(),
            std::numeric_limits<double>::infinity(),
            -std::numeric_limits<double>::infinity(),
            std::numeric_limits<double>::min(),
            std::numeric_limits<double>::max(),
            -std::numeric_limits<double>::max(),
            1e-12,
            -1e-12,
        };
        const size_t idx = static_cast<size_t>(ReadU8()) %
                           (sizeof(kSpecial) / sizeof(kSpecial[0]));
        return kSpecial[idx];
      }
    }
  }

  float ReadFloat() noexcept {
    const uint8_t mode = ReadU8() & 0x3U;
    switch (mode) {
      case 0U: {
        float v = 0.0F;
        ReadBytes(&v, sizeof(v));
        return v;
      }
      case 1U:
        return static_cast<float>(ReadDoubleInRange(-10.0, 10.0));
      case 2U:
        return static_cast<float>(ReadDoubleInRange(0.0, 5000.0));
      default: {
        static const float kSpecial[] = {
            0.0F,
            -0.0F,
            std::numeric_limits<float>::quiet_NaN(),
            std::numeric_limits<float>::infinity(),
            -std::numeric_limits<float>::infinity(),
            std::numeric_limits<float>::min(),
            std::numeric_limits<float>::max(),
            -std::numeric_limits<float>::max(),
        };
        const size_t idx = static_cast<size_t>(ReadU8()) %
                           (sizeof(kSpecial) / sizeof(kSpecial[0]));
        return kSpecial[idx];
      }
    }
  }

  size_t ReadCount(size_t max_count) noexcept {
    return static_cast<size_t>(ReadU8()) % (max_count + 1U);
  }

 private:
  uint32_t ReadU32() noexcept {
    uint32_t v = 0U;
    ReadBytes(&v, sizeof(v));
    return v;
  }

  void ReadBytes(void* dst, size_t count) noexcept {
    std::memset(dst, 0, count);
    const size_t avail = Remaining();
    const size_t n = avail < count ? avail : count;
    if (n > 0U && data_ != nullptr) {
      std::memcpy(dst, data_ + offset_, n);
    }
    offset_ += n;
  }

  const uint8_t* data_;
  size_t size_;
  size_t offset_{0U};
};

namespace detail {

constexpr size_t kSmokeCount = 4U;

using SolveFn = size_t (*)(const LobContext*, const uint32_t*, LobOutput*,
                           size_t);

inline void RunAndCheckSolver(const LobContext& ctx,
                              const std::array<uint32_t, kSmokeCount>& ranges,
                              SolveFn solve, bool is_inverse) noexcept {
  std::array<LobOutput, kSmokeCount> outs{};
  const size_t n = solve(&ctx, ranges.data(), outs.data(), kSmokeCount);
  if (n > kSmokeCount) {
    std::abort();
  }
  for (size_t i = 0U; i < n; ++i) {
    if (!std::isfinite(outs[i].elevation) ||
        !std::isfinite(outs[i].deflection) ||
        !std::isfinite(outs[i].time_of_flight) ||
        outs[i].time_of_flight < 0.0) {
      std::abort();
    }
    if (i > 0U && (outs[i].range < outs[i - 1U].range ||
                   outs[i].time_of_flight < outs[i - 1U].time_of_flight)) {
      std::abort();
    }
    if (is_inverse && outs[i].range == 0U &&
        ((outs[i].elevation > 0.0 || outs[i].elevation < 0.0) ||
         (outs[i].deflection > 0.0 || outs[i].deflection < 0.0))) {
      std::abort();
    }
  }
}

}  // namespace detail

/**
 * @brief Validates a built LobContext and runs all 4 smoke-range solvers.
 */
inline void CheckBuiltContextAndSolve(const LobContext& ctx) noexcept {
  const std::array<uint32_t, detail::kSmokeCount> kSmokeRanges = {
      {0U, 300U, 900U, 3000U}};
  const LobErrorT err = LobContextError(&ctx);
  if (err >= kLobErrorNumberOfErrors || err == kLobErrorNotFormed) {
    std::abort();
  }
  if (err != kLobErrorNone) {
    std::array<LobOutput, detail::kSmokeCount> outs{};
    if (LobSolve(&ctx, kSmokeRanges.data(), outs.data(), detail::kSmokeCount) !=
        0U) {
      std::abort();
    }
    std::array<float, LOB_SPLINE_SEGMENTS * 4U> coefs{};
    if (!std::isnan(LobContextSpeedOfSoundFps(&ctx)) ||
        !std::isnan(LobContextAirDensityLbsPerCuFt(&ctx)) ||
        !std::isnan(LobContextGravityFpsSq(&ctx)) ||
        !std::isnan(LobContextZeroAngleMoa(&ctx)) ||
        !std::isnan(LobContextZeroAzimuthMoa(&ctx)) ||
        !std::isnan(LobContextStabilityFactor(&ctx)) ||
        !std::isnan(LobContextAerodynamicJumpMoa(&ctx)) ||
        LobContextSplineCoefficients(&ctx, coefs.data(), coefs.size()) != 0U) {
      std::abort();
    }
    return;
  }

  std::array<float, LOB_SPLINE_SEGMENTS * 4U> coefs{};
  const double kSos = LobContextSpeedOfSoundFps(&ctx);
  const double kDensity = LobContextAirDensityLbsPerCuFt(&ctx);
  const double kGravity = LobContextGravityFpsSq(&ctx);
  const double kZeroAngle = LobContextZeroAngleMoa(&ctx);
  const double kZeroAzimuth = LobContextZeroAzimuthMoa(&ctx);
  const double kAeroJump = LobContextAerodynamicJumpMoa(&ctx);
  (void)LobContextStabilityFactor(&ctx);
  if (!std::isfinite(kSos) || !(kSos > 0.0) || !std::isfinite(kDensity) ||
      !(kDensity > 0.0) || !std::isfinite(kGravity) || !(kGravity > 0.0) ||
      !std::isfinite(kZeroAngle) || !std::isfinite(kZeroAzimuth) ||
      !std::isfinite(kAeroJump) ||
      LobContextSplineCoefficients(&ctx, coefs.data(), coefs.size()) !=
          coefs.size()) {
    std::abort();
  }

  struct SolverSpec {
    detail::SolveFn fn;
    bool is_inverse;
  };
  static const std::array<SolverSpec, 4U> kSolvers = {{
      {&LobSolve, false},
      {&LobSolveELR, false},
      {&LobSolveInverse, true},
      {&LobSolveInverseELR, true},
  }};
  for (size_t i = 0U; i < kSolvers.size(); ++i) {
    detail::RunAndCheckSolver(ctx, kSmokeRanges, kSolvers[i].fn,
                              kSolvers[i].is_inverse);
  }
}

}  // namespace lob_fuzz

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
