# Packaging & Upstream Distribution Guide

This guide covers local verification, automated release prerequisites, initial manual onboarding, and post-acceptance steps for distributing `lob` (`lob::lob`, licensed `GPL-3.0-or-later`) via official **vcpkg** (`microsoft/vcpkg`) and **ConanCenter** (`conan-io/conan-center-index`).

All version numbers come from `PROJECT_VERSION` in [CMakeLists.txt](../CMakeLists.txt) and must match `vX.Y.Z` release tags.

---

## 1. Local Verification

Both packaging integrations are tested across Linux, macOS, and Windows in [ci.yml](../.github/workflows/ci.yml) (`test-vcpkg` and `test-conan` jobs). You can reproduce those checks locally before pushing.

### vcpkg (local overlay mode)

1. Clone and bootstrap `microsoft/vcpkg` (once):

   ```bash
   git clone --depth 1 https://github.com/microsoft/vcpkg.git /tmp/vcpkg
   /tmp/vcpkg/bootstrap-vcpkg.sh -disableMetrics
   # Windows PowerShell: \path\to\vcpkg\bootstrap-vcpkg.bat -disableMetrics
   ```

2. Stage the local port overlay using workspace sources:

   ```bash
   rm -rf /tmp/vcpkg-overlay
   python3 packaging/vcpkg/stage.py --mode local --out-dir /tmp/vcpkg-overlay
   ```

3. Build and run [packaging/vcpkg/test-consumer](vcpkg/test-consumer) for static and dynamic triplets (example for `x64-linux` / `x64-linux-dynamic`; use `arm64-osx` / `arm64-osx-dynamic`, `x64-osx` / `x64-osx-dynamic`, or `x64-windows-static` / `x64-windows` on macOS/Windows):

   ```bash
   export VCPKG_DISABLE_METRICS=1
   for triplet in x64-linux x64-linux-dynamic; do
     rm -rf "/tmp/build-vcpkg-${triplet}" "/tmp/vcpkg-installed-${triplet}"
     cmake -S packaging/vcpkg/test-consumer \
       -B "/tmp/build-vcpkg-${triplet}" \
       -DCMAKE_TOOLCHAIN_FILE=/tmp/vcpkg/scripts/buildsystems/vcpkg.cmake \
       -DVCPKG_OVERLAY_PORTS=/tmp/vcpkg-overlay \
       -DVCPKG_TARGET_TRIPLET="${triplet}" \
       -DVCPKG_INSTALLED_DIR="/tmp/vcpkg-installed-${triplet}" \
       -DVCPKG_OVERLAY_TRIPLETS=/tmp/vcpkg/triplets/community \
       -DCMAKE_BUILD_TYPE=Release
     cmake --build "/tmp/build-vcpkg-${triplet}" --config Release --parallel
     # On Windows Visual Studio generators, run:
     #   "/tmp/build-vcpkg-${triplet}/Release/lob_consumer_test.exe"
     "/tmp/build-vcpkg-${triplet}/lob_consumer_test"
   done
   ```

   Re-run `packaging/vcpkg/stage.py --mode local` after workspace edits (`stage.py` embeds a SHA-256 fingerprint of `CMakeLists.txt`, `cmake/`, `include/`, and `source/` into the staged `portfile.cmake` so vcpkg invalidates its ABI hash automatically; you can also set `VCPKG_BINARY_SOURCES=clear` for uncached builds). Verify `<installed>/<triplet>/include/lob/` contains `lob.h`, `lob.hpp`, and `lob_export.hpp` with no `include/lob-*` or `debug/include` directories. On Windows with `x64-windows-static`, pass `-DCMAKE_MSVC_RUNTIME_LIBRARY='MultiThreaded$<$<CONFIG:Debug>:Debug>'` when configuring the consumer project to match vcpkg's `/MT` CRT linkage.

### Conan 2 (local offline mode)

1. Install Conan 2 (`>=2.0.9`) and detect a default profile:

   ```bash
   python3 -m pip install "conan>=2.0.9"
   conan profile detect --force
   ```

2. Stage the offline recipe (`exports_sources` variant) and run `conan create` for both static and shared builds (which also builds and runs `test_package`):

   ```bash
   rm -rf /tmp/conan-recipe
   python3 packaging/conan/stage.py --mode local --out-dir /tmp/conan-recipe

   VERSION="$(python3 -c 'import pathlib, re; print(re.search(r"(?m)^\s*VERSION\s+(\d+\.\d+\.\d+)\s*$", pathlib.Path("CMakeLists.txt").read_text(encoding="utf-8")).group(1))')"

   conan create /tmp/conan-recipe/all --version="${VERSION}" -o "lob/*:shared=False" -s build_type=Release --build=missing
   conan create /tmp/conan-recipe/all --version="${VERSION}" -o "lob/*:shared=True" -s build_type=Release --build=missing
   ```

   On Windows, also test `-o "lob/*:shared=False" -s build_type=Debug` to verify `LOB_STATIC_DEFINE` linkage in Debug builds.

### Staging unit tests

```bash
python3 -m unittest discover -s packaging/vcpkg -p "*_test.py" -v
python3 -m unittest discover -s packaging/conan -p "*_test.py" -v
python3 -m unittest discover -s .github/scripts -p "upstream_package_bump_test.py" -v
```

---

## 2. Prerequisites for Automated Release PRs

Tag pushes matching `vX.Y.Z` trigger [publish-vcpkg.yml](../.github/workflows/publish-vcpkg.yml), [publish-conan.yml](../.github/workflows/publish-conan.yml), and [publish-spack.yml](../.github/workflows/publish-spack.yml) (alongside [publish-pub.yml](../.github/workflows/publish-pub.yml)). Each workflow checks upstream via `.github/scripts/upstream_package_bump.py check-upstream`:

- If `lob` does not yet exist upstream (HTTP `404`), or if `X.Y.Z` is already present upstream, the workflow skips cleanly with exit status `0`.
- Both workflows also support `workflow_dispatch` with `dry_run` (default `true`) and optional `tag`.
- If `UPSTREAM_PR_TOKEN` is unset (or `dry_run=true`), the workflow still stages, validates, and uploads the rendered port/recipe as a workflow artifact without pushing or opening a PR.

To enable automated upstream PR creation on `vX.Y.Z` tags:

1. **Maintain upstream forks under `joelbenway`:**
   - `joelbenway/vcpkg` (fork of `microsoft/vcpkg`)
   - `joelbenway/conan-center-index` (fork of `conan-io/conan-center-index`)
   - `joelbenway/spack-packages` (fork of `spack/spack-packages`)
2. **Repository secret `UPSTREAM_PR_TOKEN`:**
   - GitHub personal access token with `public_repo` scope able to push branches (`lob-vX.Y.Z`) to `joelbenway/vcpkg`, `joelbenway/conan-center-index`, and `joelbenway/spack-packages` and open PRs upstream.
3. **GitHub App release credentials (`RELEASE_APP_ID` and `RELEASE_APP_PRIVATE_KEY`):**
   - Configure repository variable `vars.RELEASE_APP_ID` and repository secret `secrets.RELEASE_APP_PRIVATE_KEY` (already used by [release.yml](../.github/workflows/release.yml) when creating the `vX.Y.Z` tag so tag-triggered workflows such as `publish-pub.yml`, `publish-vcpkg.yml`, and `publish-conan.yml` run automatically—tags created with `GITHUB_TOKEN` do not trigger downstream tag workflows).

---

## 3. Initial Manual Onboarding PRs

Because `microsoft/vcpkg` and `conan-io/conan-center-index` require human review and maintainer onboarding conventions for brand-new packages, submit the first PR to each registry manually against the first `vX.Y.Z` release tag created after the CMake install rule fixes land.

### Step A: Tag and hash the release tarball

1. Ensure the `v<version>` Git tag (matching `PROJECT_VERSION` in `CMakeLists.txt`) is pushed and its release tarball is downloadable from GitHub:

   ```bash
   VERSION="<X.Y.Z>"
   curl -fsSL "https://github.com/joelbenway/lob/archive/refs/tags/v${VERSION}.tar.gz" \
     -o "/tmp/lob-v${VERSION}.tar.gz"
   python3 .github/scripts/upstream_package_bump.py hashes \
     --archive "/tmp/lob-v${VERSION}.tar.gz"
   ```

   Record the printed `sha256` (64 hex chars) and `sha512` (128 hex chars).

### Step B: Submit initial PR to `microsoft/vcpkg`

1. Stage the release port from `packaging/vcpkg/ports/lob/`:

   ```bash
   rm -rf /tmp/vcpkg-release
   python3 packaging/vcpkg/stage.py \
     --mode release \
     --version "${VERSION}" \
     --sha512 "<SHA512>" \
     --out-dir /tmp/vcpkg-release
   ```

2. Clone `joelbenway/vcpkg`, sync with `microsoft/vcpkg`, bootstrap, and install the port files:

   ```bash
   git clone https://github.com/joelbenway/vcpkg.git /tmp/vcpkg-fork
   cd /tmp/vcpkg-fork
   git remote add upstream https://github.com/microsoft/vcpkg.git
   git fetch upstream master
   git checkout -B "lob-v${VERSION}" upstream/master
   ./bootstrap-vcpkg.sh -disableMetrics

   mkdir -p ports/lob
   cp -R /tmp/vcpkg-release/lob/. ports/lob/
   ```

3. Format the manifest and commit `ports/lob`:

   ```bash
   ./vcpkg format-manifest ports/lob/vcpkg.json
   git add ports/lob
   git commit -m "[lob] Add port at version ${VERSION}"
   ```

4. Update the vcpkg baseline/version database and commit `versions/`:

   ```bash
   ./vcpkg x-add-version lob
   git add versions
   git commit -m "[lob] Update version database for ${VERSION}"
   ```

5. Verify the port builds from the GitHub release tarball and passes the consumer smoke test:

   ```bash
   export VCPKG_DISABLE_METRICS=1
   ./vcpkg install lob --triplet=x64-linux --x-install-root=/tmp/vcpkg-verify
   cmake -S /path/to/lob/packaging/vcpkg/test-consumer \
     -B /tmp/build-vcpkg-verify \
     -DCMAKE_TOOLCHAIN_FILE=/tmp/vcpkg-fork/scripts/buildsystems/vcpkg.cmake \
     -DVCPKG_TARGET_TRIPLET=x64-linux \
     -DVCPKG_INSTALLED_DIR=/tmp/vcpkg-verify-manifest \
     -DCMAKE_BUILD_TYPE=Release
   cmake --build /tmp/build-vcpkg-verify --config Release --parallel
   /tmp/build-vcpkg-verify/lob_consumer_test
   ```

   (With `ports/lob` already committed in `/tmp/vcpkg-fork`, `--overlay-ports` is not needed for the manifest build.)

6. Push `lob-v${VERSION}` to `joelbenway/vcpkg` and open a PR against `microsoft/vcpkg` (`master`), completing the upstream PR checklist:

   ```bash
   git -C /tmp/vcpkg-fork push -u origin "lob-v${VERSION}"
   ```

### Step C: Submit initial PR to `conan-io/conan-center-index`

1. Return to your `lob` checkout and stage the release recipe from `packaging/conan/recipes/lob/`:

   ```bash
   cd /path/to/lob
   rm -rf /tmp/conan-release
   python3 packaging/conan/stage.py \
     --mode release \
     --version "${VERSION}" \
     --sha256 "<SHA256>" \
     --out-dir /tmp/conan-release
   ```

2. Verify `conan create` downloads the GitHub release tarball, verifies its SHA-256, builds static and shared packages, and passes `test_package`:

   ```bash
   conan create /tmp/conan-release/all --version="${VERSION}" -o "lob/*:shared=False" -s build_type=Release --build=missing
   conan create /tmp/conan-release/all --version="${VERSION}" -o "lob/*:shared=True" -s build_type=Release --build=missing
   ```

3. From your `lob` checkout, clone `joelbenway/conan-center-index`, sync with `conan-io/conan-center-index`, and populate `recipes/lob/`:

   ```bash
   cd /path/to/lob
   git clone --filter=blob:none https://github.com/joelbenway/conan-center-index.git /tmp/cci-fork
   git -C /tmp/cci-fork remote add upstream https://github.com/conan-io/conan-center-index.git
   git -C /tmp/cci-fork fetch upstream master
   git -C /tmp/cci-fork checkout -B "lob-v${VERSION}" upstream/master

   python3 .github/scripts/upstream_package_bump.py update-conan \
     --staged-dir /tmp/conan-release \
     --target-dir /tmp/cci-fork/recipes/lob \
     --version "${VERSION}" \
     --sha256 "<SHA256>"
   ```

4. Commit, push to `joelbenway/conan-center-index`, and open a PR against `conan-io/conan-center-index` (`master`):

   ```bash
   cd /tmp/cci-fork
   git add recipes/lob
   git commit -m "lob: add ${VERSION}"
   git push -u origin "lob-v${VERSION}"
   ```

   Complete the ConanCenter new-recipe PR template and address any CI review feedback (and mirror any accepted template improvements back into `packaging/vcpkg/`, `packaging/conan/`, or `packaging/spack/`).

### Step D: Submit initial PR to `spack/spack-packages`

1. Return to your `lob` checkout, clone `joelbenway/spack-packages`, sync with `spack/spack-packages` (`develop`), and copy [packaging/spack/packages/lob/package.py](spack/packages/lob/package.py) into `repos/spack_repo/builtin/packages/lob/package.py` (updating the version and SHA-256 if releasing a newer tag):

   ```bash
   cd /path/to/lob
   git clone --filter=blob:none https://github.com/joelbenway/spack-packages.git /tmp/spack-packages-fork
   git -C /tmp/spack-packages-fork remote add upstream https://github.com/spack/spack-packages.git
   git -C /tmp/spack-packages-fork fetch upstream develop
   git -C /tmp/spack-packages-fork checkout -B "lob-v${VERSION}" upstream/develop
   mkdir -p /tmp/spack-packages-fork/repos/spack_repo/builtin/packages/lob
   cp packaging/spack/packages/lob/package.py /tmp/spack-packages-fork/repos/spack_repo/builtin/packages/lob/package.py
   ```

2. Point Spack at the copied repository and verify (`spack audit packages lob`, `spack install lob@${VERSION}+shared`, `spack install lob@${VERSION}~shared`, and capture `spack debug report` for the PR):

   ```bash
   spack repo set --destination /tmp/spack-packages-fork builtin
   spack audit packages lob
   spack install --no-cache "lob@${VERSION}+shared"
   spack install --no-cache "lob@${VERSION}~shared"
   spack debug report
   ```

3. Commit with DCO sign-off (`git commit -s`), push, and open a PR against `spack/spack-packages` (`develop`):

   ```bash
   cd /tmp/spack-packages-fork
   git add repos/spack_repo/builtin/packages/lob/package.py
   git commit -s -m "lob: new package at v${VERSION}"
   git push -u origin "lob-v${VERSION}"
   ```

---

## 4. Post-Acceptance Checklist

Once both initial upstream PRs have merged:

1. **Update [README.md](../README.md):**
   - Add C++ package manager installation snippets for **vcpkg** (`vcpkg install lob` / `vcpkg.json` dependency + `find_package(lob CONFIG REQUIRED)` + `target_link_libraries(... PRIVATE lob::lob)`) and **Conan 2** (`lob/<version>` requirement).
2. **Update [.github/workflows/release.yml](../.github/workflows/release.yml):**
   - Add vcpkg and ConanCenter lines to the GitHub Release notes template inside the `github-release` job.
3. **Verify automated bump workflows:**
   - Run `workflow_dispatch` with `dry_run: true` on `publish-vcpkg.yml` and `publish-conan.yml` (if testing against a newer unreleased/test tag) or verify on the next `vX.Y.Z` release that `check-upstream` detects the prior upstream version, sets `should_publish=true`, and opens automated bump PRs cleanly.
