# Hacking

Here is some wisdom to help you build and test this project as a developer and potential contributor.

If you plan to contribute, please read the [CONTRIBUTING](CONTRIBUTING.md) guide.

## TL;DR The Nix way

A declarative development environment for this project is available via the [Nix][1] package manager on both Linux and Mac systems through the included [flake](flake.nix). With Nix installed and flakes enabled invoke ```nix develop .#dev``` in the root project directory. Nix will fetch all the same development tools used to author this project and can even generate a `CMakeUserPresets.json` for your system. Included is a build system comprised from [CMake][2], [Ninja][3], and [Mold][4]. Other utilities include [clangd, clang-format, clang-tidy][5], [codespell][6], [cppcheck][7], [doxygen][8], and [lcov][9].

## Developer mode

Build system targets that are only useful for developers of this project are hidden if the `LOB_DEVELOPER_MODE` option is disabled. Enabling this option makes tests and other developer targets and options available. Not enabling this option means that you are a consumer of this project and thus you have no need for these targets and options.

Developer mode is always set to on in CI workflows.

### Presets

This project makes use of [presets][10] to simplify the process of configuring the project. As a developer, you are recommended to always have the [latest CMake version][11] installed to make use of the latest Quality-of-Life additions.

You have a few options to pass `LOB_DEVELOPER_MODE` to the configure command, but this project prefers to use presets.

As a developer, you should create a `CMakeUserPresets.json` file at the root of the project:

```json
{
  "version": 2,
  "cmakeMinimumRequired": {
    "major": 3,
    "minor": 14,
    "patch": 0
  },
  "configurePresets": [
    {
      "name": "dev",
      "binaryDir": "${sourceDir}/build/dev",
      "inherits": ["dev-mode", "ci-<os>"],
      "cacheVariables": {
        "CMAKE_BUILD_TYPE": "Debug"
      }
    }
  ],
  "buildPresets": [
    {
      "name": "dev",
      "configurePreset": "dev",
      "configuration": "Debug"
    }
  ],
  "testPresets": [
    {
      "name": "dev",
      "configurePreset": "dev",
      "configuration": "Debug",
      "output": {
        "outputOnFailure": true
      }
    }
  ]
}
```

You should replace `<os>` in your newly created presets file with the name of the operating system you have, which may be `win64`, `linux` or `darwin`. You can see what these correspond to in the [`CMakePresets.json`](CMakePresets.json) file.

`CMakeUserPresets.json` is also the perfect place in which you can put all sorts of things that you would otherwise want to pass to the configure command in the terminal.

> **Note**
> Some editors are pretty greedy with how they open projects with presets.
> Some just randomly pick a preset and start configuring without your consent,
> which can be confusing. Make sure that your editor configures when you
> actually want it to, for example in CLion you have to make sure only the
> `dev-dev preset` has `Enable profile` ticked in
> `File > Settings... > Build, Execution, Deployment > CMake` and in Visual
> Studio you have to set the option `Never run configure step automatically`
> in `Tools > Options > CMake` **prior to opening the project**, after which
> you can manually configure using `Project > Configure Cache`.

### Configure, build and test

If you followed the above instructions, then you can configure, build and test the project respectively with the following commands from the project root on any operating system with any build system:

```sh
cmake --preset=dev
cmake --build --preset=dev
ctest --preset=dev
```

If you are using a compatible editor (e.g. VSCode) or IDE (e.g. CLion, VS), you will also be able to select the above created user presets for automatic integration.

Please note that both the build and test commands accept a `-j` flag to specify the number of jobs to use, which should ideally be specified to the number of threads your CPU has. You may also want to add that to your preset using the `jobs` property, see the [presets documentation][10] for more details.

### JavaScript and WebAssembly

The `@joelbenway/lob` package uses the committed `wasm` preset and npm:

```sh
nix develop --command bash -c "npm install"
nix develop --command bash -c "npm run build:wasm"
nix develop --command bash -c "npm test"
nix develop --command bash -c "npm run lint && npm run format:check"
```

The build writes `lob.mjs`, `lob.wasm`, `index.mjs`, and the package
metadata to `build/wasm/`. `nix build .#lob-wasm` builds and tests the
package derivation. Without Nix, install emsdk 3.1.73, activate it,
source `emsdk_env.sh`, and run `cmake --preset=wasm &&
cmake --build --preset=wasm`. See
[wasm/README.md](wasm/README.md).

### Python

The `lob-ballistics` Python package builds with `scikit-build-core` and a C++14
toolchain. From a Python 3.10+ environment with `scikit-build-core` and `build`
installed:

```sh
python3 -m pip install --no-build-isolation .
python3 -m unittest discover -s python/test -p "test_*.py"
python3 -m build
```

See [python/README.md](python/README.md) for package usage documentation.

### Dart Bindings

The `lob` Dart and Flutter package lives under `dart/` and requires Dart 3.10+
(included in `nix develop .#dev`). Format, analyze, and run the native FFI VM
tests and example directly against the in-repo source tree:

```sh
nix develop .#dev --command bash -c "
  cd dart &&
  dart pub get &&
  dart format --output=none --set-exit-if-changed . &&
  dart analyze --fatal-infos &&
  dart test -p vm &&
  dart run example/lob_example.dart
"
```

To test the Web backend (`dart test -p chrome`), generate `dartdoc` (`dart doc`),
or assemble a self-contained `pub.dev` package, build `lob_standalone.wasm` and
stage into `build/dart/` with `cmake/stage-dart.cmake`:

```sh
nix develop .#dev --command bash -c "
  cmake --preset=wasm &&
  cmake --build build/wasm --target lob_wasm_standalone &&
  cmake -DWASM_PATH=build/wasm/lob_standalone.wasm -DOUT_DIR=build/dart -P cmake/stage-dart.cmake &&
  cd build/dart &&
  dart pub get &&
  dart test -p vm &&
  dart test -p chrome &&
  dart run example/lob_example.dart &&
  dart doc --validate-links
"
```

Because root `.gitignore` ignores `build/`, `dart pub publish --dry-run` (and
`dart pub publish`) hides staged files if run inside `build/dart/`. Always stage
to a temporary directory outside `build/` when validating or publishing the
package archive:

```sh
nix develop .#dev --command bash -c '
  tmp=$(mktemp -d)
  trap "rm -rf \"$tmp\"" EXIT
  cmake -DWASM_PATH=build/wasm/lob_standalone.wasm -DOUT_DIR="$tmp/lob" -P cmake/stage-dart.cmake
  (cd "$tmp/lob" && dart pub get && dart pub publish --dry-run)
'
```

To run the Doxygen Dart filter (`docs/filter_dart.py`) unit tests:

```sh
nix develop .#dev --command bash -c "python3 -m unittest discover -s docs -p 'filter_dart_test.py'"
```

See [dart/README.md](dart/README.md) for package usage documentation.

### Fuzzing

LibFuzzer targets (`fuzz_builder_config` and `fuzz_builder_tables`) build with Clang, ASan, and UBSan using the `ci-fuzz` preset inside the `.#fuzz` Nix shell:

```sh
nix develop .#fuzz --command bash -c "cmake --preset=ci-fuzz && cmake --build build/fuzz -j \$(nproc)"
```

To deterministically replay the committed seed corpora (`-runs=0`) with strict sanitizer options:

```sh
nix develop .#fuzz --command cmake --build build/fuzz -t fuzz-replay
```

To run a local fuzzing session against a scratch copy of the seed corpus (default `FUZZ_DURATION=60` seconds per target):

```sh
nix develop .#fuzz --command bash -c "FUZZ_DURATION=60 cmake --build build/fuzz -t fuzz-builder-config"
# or: fuzz-builder-tables, or `fuzz` to run both targets
```

Artifacts and scratch corpora are written under `build/fuzz/fuzz-work/` (never mutating `fuzz/corpus/`). To minimize a target's working corpus into `build/fuzz/fuzz-cache/`, use `fuzz-merge-builder-config` or `fuzz-merge-builder-tables`.

To reproduce and minimize a CI crash artifact (`crash-<hash>`, `leak-<hash>`, or `timeout-<hash>`):

```sh
nix develop .#fuzz --command bash -c '
  export ASAN_OPTIONS="detect_leaks=1:detect_stack_use_after_return=1:abort_on_error=1"
  export UBSAN_OPTIONS="print_stacktrace=1:halt_on_error=1"
  ./build/fuzz/fuzz/fuzz_<target> path/to/crash-<hash>
  ./build/fuzz/fuzz/fuzz_<target> -minimize_crash=1 -max_total_time=30 \
    -exact_artifact_path=minimized_reproducer path/to/crash-<hash>
'
```

When fixing a fuzzer finding, add a targeted unit test in `test/source/` as the primary regression guard and commit the minimized reproducer to `fuzz/corpus/<target>/` so the PR `fuzz-replay` job replays it automatically.

### Developer mode targets

These are targets you may invoke using the build command from above, with an additional `-t <target>` flag:

#### `coverage`

Available if `ENABLE_COVERAGE` is enabled. This target processes the output of the previously run tests when built with coverage configuration. The commands this target runs can be found in the `COVERAGE_TRACE_COMMAND` and `COVERAGE_HTML_COMMAND` cache variables. The trace command produces an info file by default, which can be submitted to services with CI integration. The HTML command uses the trace command's output to generate an HTML document to `<binary-dir>/coverage_html` by default.

#### `docs`

Available if `BUILD_DOCS` is enabled. Builds to documentation using Doxygen. The output will go to `<binary-dir>/docs` by default (customizable using `DOXYGEN_OUTPUT_DIRECTORY`).

#### `format-check` and `format-fix`

These targets run `clang-format` on C/C++ sources to check errors and fix them respectively. If `npm` is found on the system, these targets also run `prettier` (via `${NPM_COMMAND} run format:check` and `${NPM_COMMAND} run format`) on JavaScript, TypeScript, JSON, and HTML sources (requiring `npm install` or `npm ci` at the repository root). If `npm` is not installed, the JavaScript/TypeScript formatting is skipped and only C/C++ sources are formatted. Customization of C/C++ formatting is available using the `FORMAT_PATTERNS` and `FORMAT_COMMAND` cache variables.

#### `fuzz`, `fuzz-replay`, `fuzz-builder-config`, `fuzz-builder-tables`

Available when `ENABLE_FUZZING` is enabled (e.g., via `--preset=ci-fuzz`). `fuzz-replay` deterministically replays `fuzz/corpus/` with `-runs=0`, while `fuzz-builder-config`, `fuzz-builder-tables`, and `fuzz` run live fuzzing sessions controlled by `FUZZ_DURATION` (default `60`) and `FUZZ_TIMEOUT` (default `5`). `fuzz-merge-builder-config` and `fuzz-merge-builder-tables` minimize working corpora into `FUZZ_CACHE_DIR`.

#### `run-examples`

Runs all the examples created by the `add_example` command.

#### `spell-check` and `spell-fix`

These targets run the codespell tool on the codebase to check errors and to fix them respectively. Customization available using the `SPELL_COMMAND` cache variable.

## Running tests on Windows with `BUILD_SHARED_LIBS=ON`

If you are building a shared library on Windows, you must add the path to the DLL file to `PATH` when you want to run tests. One way you could do that is by using PowerShell and writing a script for it, e.g. `env.ps1` at the project root:

```powershell
$oldPrompt = (Get-Command prompt).ScriptBlock

function prompt() { "(Debug) $(& $oldPrompt)" }

$VsInstallPath = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -Property InstallationPath
$Env:Path += ";$VsInstallPath\Common7\IDE;$Pwd\build\dev\Debug"
```

Then you can source this script by running `. env.ps1`. This particular example will only work for Debug builds.

### Passing `PATH` to editors

Make sure you launch your editor of choice from the console with the above script sourced. Look for `(Debug)` in the prompt to confirm, then run e.g. `code .` for VScode or `devenv .` for Visual Studio.

[1]: https://nixos.org/
[2]: https://cmake.org/
[3]: https://ninja-build.org/
[4]: https://github.com/rui314/mold
[5]: https://clang.llvm.org/extra/index.html
[6]: https://github.com/codespell-project/codespell
[7]: http://cppcheck.net/
[8]: https://www.doxygen.nl/index.html
[9]: https://github.com/linux-test-project/lcov
[10]: https://cmake.org/cmake/help/latest/manual/cmake-presets.7.html
[11]: https://cmake.org/download/
