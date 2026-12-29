// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { test } from "node:test";

const wasmPath = new URL(
  "../../build/wasm/lob_standalone.wasm",
  import.meta.url,
);

function createImports(mod) {
  const imports = {};
  const allowedImports = new Set([
    "env:emscripten_notify_memory_growth",
    "env:__assert_fail",
    "env:abort",
    "wasi_snapshot_preview1:proc_exit",
    "wasi_snapshot_preview1:fd_close",
    "wasi_snapshot_preview1:fd_seek",
    "wasi_snapshot_preview1:fd_write",
  ]);

  for (const imp of WebAssembly.Module.imports(mod)) {
    const key = `${imp.module}:${imp.name}`;
    assert.ok(
      allowedImports.has(key),
      `Unexpected standalone WASM import: ${key} (${imp.kind})`,
    );
    assert.equal(imp.kind, "function", `Expected function import for ${key}`);
    imports[imp.module] ??= {};
    if (key === "env:emscripten_notify_memory_growth") {
      imports[imp.module][imp.name] = () => {};
    } else {
      imports[imp.module][imp.name] = (...args) => {
        throw new Error(`Unexpected call to stubbed import ${key}(${args})`);
      };
    }
  }
  return imports;
}

function readCString(memory, ptr) {
  const bytes = new Uint8Array(memory.buffer);
  let end = ptr;
  while (end < bytes.length && bytes[end] !== 0) {
    end++;
  }
  return new TextDecoder("utf8").decode(bytes.subarray(ptr, end));
}

test("lob_standalone.wasm exports unminified C API and minimal imports", async () => {
  const bytes = readFileSync(wasmPath);
  const mod = await WebAssembly.compile(bytes);

  const exportMap = new Map(
    WebAssembly.Module.exports(mod).map((exp) => [exp.name, exp.kind]),
  );

  assert.equal(exportMap.get("memory"), "memory");
  for (const fn of [
    "malloc",
    "free",
    "LobVersion",
    "LobBuilderSize",
    "LobContextSize",
    "LobContextError",
    "LobBuilderInit",
    "LobBuilderBuild",
    "LobSolve",
    "LobWasmWindPointSize",
    "LobWasmOutputSize",
    "LobWasmOutputsToDoubles",
  ]) {
    assert.equal(exportMap.get(fn), "function", `Missing export: ${fn}`);
  }

  const header = readFileSync(
    new URL("../../include/lob/lob.h", import.meta.url),
    "utf8",
  );
  const names = header
    .split("\n")
    .filter((line) => line.startsWith("LOB_EXPORT"))
    .map((line) => /\b(Lob\w+)\(/.exec(line)?.[1])
    .filter(Boolean);
  assert.equal(names.length, 107);
  for (const name of names) {
    assert.equal(
      exportMap.get(name),
      "function",
      `Missing Lob* export: ${name}`,
    );
  }

  const imports = createImports(mod);
  const instance = await WebAssembly.instantiate(mod, imports);
  const exports = instance.exports;
  exports._initialize?.();

  const cmake = readFileSync(
    new URL("../../CMakeLists.txt", import.meta.url),
    "utf8",
  );
  const verMatch = /^\s*VERSION\s+(\d+)\.(\d+)\.(\d+)\s*$/m.exec(cmake);
  assert.ok(verMatch, "PROJECT_VERSION in CMakeLists.txt");
  const expectedVersion = `${verMatch[1]}.${verMatch[2]}.${verMatch[3]}`;
  assert.equal(
    readCString(exports.memory, exports.LobVersion()),
    expectedVersion,
  );
});

test("lob_standalone.wasm builds and solves without JS glue", async () => {
  const bytes = readFileSync(wasmPath);
  const mod = await WebAssembly.compile(bytes);
  const instance = await WebAssembly.instantiate(mod, createImports(mod));
  const e = instance.exports;
  e._initialize?.();

  const builder = e.malloc(e.LobBuilderSize());
  const ctx = e.malloc(e.LobContextSize());
  const rangesPtr = e.malloc(2 * 4);
  const outsPtr = e.malloc(2 * e.LobWasmOutputSize());
  const doublesPtr = e.malloc(2 * 6 * 8);

  assert.ok(builder && ctx && rangesPtr && outsPtr && doublesPtr);

  try {
    e.LobBuilderInit(builder);
    e.LobBuilderBallisticCoefficientPsi(builder, 0.243);
    e.LobBuilderBCDragFunction(builder, 7);
    e.LobBuilderDiameterInch(builder, 0.308);
    e.LobBuilderMassGrains(builder, 168);
    e.LobBuilderInitialVelocityFps(builder, 2700.5);
    e.LobBuilderZeroDistanceYds(builder, 100);
    e.LobBuilderBuild(builder, ctx);

    assert.equal(e.LobContextError(ctx), 0);

    new Uint32Array(e.memory.buffer, rangesPtr, 2).set([0, 300]);
    const solved = e.LobSolve(ctx, rangesPtr, outsPtr, 2);
    assert.equal(solved, 2);

    e.LobWasmOutputsToDoubles(outsPtr, solved, doublesPtr);
    const out = new Float64Array(e.memory.buffer, doublesPtr, 12);
    assert.equal(out[0], 0);
    assert.equal(out[1], 2700.5);
    assert.ok(out[1] / e.LobContextSpeedOfSoundFps(ctx) > 2);
    assert.equal(out[6], 300);
    assert.ok(out[7] > 2000 && out[7] < 2700.5);
    const sos = e.LobContextSpeedOfSoundFps(ctx);
    assert.ok(out[7] / sos > 0 && out[7] / sos < out[1] / sos);
  } finally {
    e.LobBuilderDestroy(builder);
    e.free(doublesPtr);
    e.free(outsPtr);
    e.free(rangesPtr);
    e.free(ctx);
    e.free(builder);
  }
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
