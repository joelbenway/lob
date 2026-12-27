// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

import assert from "node:assert/strict";
import test from "node:test";

import { formatNumber, formatVelocity } from "../format.mjs";

test("formatNumber formats finite values and marks non-finite as dash", () => {
  assert.equal(formatNumber(12.345, 2), "12.35");
  assert.equal(formatNumber(0, 3), "0.000");
  assert.equal(formatNumber(Number.NaN, 1), "—");
  assert.equal(formatNumber(Number.POSITIVE_INFINITY, 1), "—");
  assert.equal(formatNumber(Number.NEGATIVE_INFINITY, 1), "—");
});

test("formatVelocity preserves sub-1 fps precision and fractional velocities", () => {
  assert.equal(formatVelocity(Number.NaN), "—");
  assert.equal(formatVelocity(Number.POSITIVE_INFINITY), "—");
  assert.equal(formatVelocity(-0), "0");
  assert.equal(formatVelocity(0), "0");
  assert.equal(formatVelocity(1e-200), "1e-200");
  assert.equal(formatVelocity(0.0005), "0.0005");
  assert.equal(formatVelocity(0.25), "0.25");
  assert.equal(formatVelocity(0.5), "0.5");
  assert.equal(formatVelocity(0.9999), "1");
  assert.equal(formatVelocity(1), "1.0");
  assert.equal(formatVelocity(1.25), "1.3");
  assert.equal(formatVelocity(2700), "2700.0");
  assert.equal(formatVelocity(2700.5), "2700.5");
});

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
