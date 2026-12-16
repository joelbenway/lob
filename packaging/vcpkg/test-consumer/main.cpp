// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

#include <lob/lob.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <lob/lob.hpp>

namespace {

bool Check(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "Consumer smoke test failed: " << message << "\n";
    return false;
  }
  return true;
}

}  // namespace

int main() {
  const char* version = LobVersion();
  if (!Check(version != nullptr && version[0] != '\0',
             "LobVersion() must return a non-empty string")) {
    return EXIT_FAILURE;
  }
  if (!Check(LobBuilderSize() > 0U, "LobBuilderSize() must be positive")) {
    return EXIT_FAILURE;
  }

  lob::Builder builder;
  const lob::Context ctx = builder.BallisticCoefficientPsi(0.425)
                               .InitialVelocityFps(2700)
                               .ZeroDistanceYds(100.0)
                               .Build();
  if (!Check(ctx.error == lob::ErrorT::kNone,
             "lob::Builder::Build() must succeed without error")) {
    return EXIT_FAILURE;
  }

  const std::array<uint32_t, 3> ranges = {0U, 300U, 600U};
  std::array<lob::Output, 3> outputs{};
  const size_t count = lob::Solve(ctx, ranges, &outputs);
  if (!Check(count == 3U, "lob::Solve() must produce 3 outputs")) {
    return EXIT_FAILURE;
  }
  if (!Check(std::isfinite(outputs[2].elevation) && outputs[2].elevation < 0.0,
             "Drop at 600 ft must be finite and negative")) {
    return EXIT_FAILURE;
  }

  return EXIT_SUCCESS;
}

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
