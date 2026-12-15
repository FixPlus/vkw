# Agent build and test guide

## Environment and outputs

- This is `vkw`, a C++20 Vulkan wrapper with a C ABI shared runtime.
- Run Nix commands in the `NixOS` WSL distribution. `REPO_ROOT` represents the
  checkout root: `$env:REPO_ROOT` is its Windows path in PowerShell, and
  `$REPO_ROOT` is its translated Linux path in WSL Bash.
- Native flake outputs support `x86_64-linux` and `aarch64-linux`. The Windows
  cross-build runs on `x86_64-linux` and produces Windows x64 MSVC-ABI binaries
  using Clang, LLD, and Microsoft's SDK/STL/CRT. It is Release-only and uses `/MD`.
- Put build directories, output links, copied packages, and temporary helpers
  under ignored `build/`. Keep Linux, Windows cross, and native MSVC build
  directories separate.

## Enter WSL and prepare the shell

From PowerShell, while inside the checkout:

```powershell
$env:REPO_ROOT = (git rev-parse --show-toplevel).Trim()
$repoWslEnvEntries = @(
    $env:WSLENV -split ':' | Where-Object { $_ -and $_ -notmatch '^REPO_ROOT(/|$)' }
)
$env:WSLENV = ($repoWslEnvEntries + 'REPO_ROOT/p') -join ':'
wsl -d NixOS
```

`WSLENV`'s `/p` flag translates the path when forwarding `REPO_ROOT` between
Windows and WSL. If already in WSL at the checkout root, initialize it with
`export REPO_ROOT="$PWD"` instead.

Then run inside WSL Bash:

```bash
: "${REPO_ROOT:?Set REPO_ROOT to the checkout root}"
cd "$REPO_ROOT"
export NIX_CONFIG="${NIX_CONFIG:-}
extra-experimental-features = nix-command flakes"

# Git must be available inside WSL, including for Nix's submodule fetcher.
# This supplies Git without changing the NixOS system configuration.
nix shell github:NixOS/nixpkgs/a349d4b3ce421fa2a68b233bf13609665ebf0884#git --command bash

git submodule update --init --recursive
mkdir -p build
```

Keep this Git-enabled shell open for the commands below. The bootstrap Git pin
matches `flake.nix`; update it when changing the flake's Nixpkgs revision.
When automating from PowerShell, write multiline Bash helpers under `build/`
with LF endings. For example, invoke `build/nix-helper.sh` from PowerShell with:

```powershell
wsl -d NixOS --cd "$env:REPO_ROOT" --exec bash -l build/nix-helper.sh
```

This selects the repository as the working directory and avoids nested
PowerShell/Bash quoting problems.

## Build and test Linux

```bash
nix build .#vkw --out-link build/nix-linux
nix flake check -L
```

`build/nix-linux` links to the installed runtime, headers, and CMake package.
The host-system checks build the library, run its GoogleTest suite through
CTest, and run the installed consumer with default options and with exceptions
disabled/reference guard enabled. Both configurations run the unit tests with
SwiftShader's CPU Vulkan driver, without GPU access.
Successful builds/checks are cached; relevant source changes trigger rebuilds.
`nix flake check` builds the derivations declared under `checks.<system>` in
`flake.nix`; the package's `checkPhase` invokes CTest, which discovers the tests
registered by `gtest_discover_tests` in `test/unit/CMakeLists.txt`.

Evaluate every supported system without building foreign-architecture binaries:

```bash
nix flake check --all-systems --no-build
```

On this x86-64 WSL host, that evaluates ARM64 outputs; it does not build or run
ARM64 binaries. Report evaluation separately from build/runtime verification.

## Develop using Nix dependencies

Use the noninteractive form in agent tools:

```bash
nix develop --command cmake -S . -B build/nix-dev -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug -DVKW_ENABLE_EXAMPLE_BUILD=ON
nix develop --command cmake --build build/nix-dev --parallel 4
nix develop --command ctest --test-dir build/nix-dev --output-on-failure --no-tests=error
```

For interactive work, `nix develop` opens a shell with the same dependencies;
`exit` returns to the previous shell. The main CMake build compiles the library,
examples, and unit tests. `BUILD_TESTING` defaults to `ON`; setting it to `OFF`
omits the tests and GoogleTest dependency. GoogleTest is supplied by Nix, or by
an installed CMake package for ordinary builds (`GTest_DIR`/`CMAKE_PREFIX_PATH`).
It is not fetched at configure time or exported as a library dependency.

Add new `TEST` cases under `test/unit`, and list additional source files on the
`vkw_unit_tests` target. CTest discovers cases when tests run (`PRE_TEST`), so
cross-compilation never executes a Windows binary during the build. Use
`ctest --test-dir build/nix-dev -L unit --output-on-failure` to select unit tests.
The starter test constructs `vkw::Library` and queries the loader's API version.
The device test creates an instance/device, fills a buffer via a submitted
command buffer, and checks mapped memory after synchronization. It asserts the
selected device is SwiftShader when configured for it, so a host GPU fallback
fails the test. These tests are headless and need no physical GPU.

`nix develop` supplies `VKW_TEST_SWIFTSHADER_ICD`; CMake uses it as the default
for the cache variable of the same name. CTest sets `VK_DRIVER_FILES` for each
test only. Existing applications/examples keep normal driver selection.
Outside Nix, configure `-DVKW_TEST_SWIFTSHADER_ICD=/absolute/path/to/vk_swiftshader_icd.json`
using a target-platform SwiftShader build. Explicitly set this cache variable
to an empty string to test a system driver instead (a working ICD is required).
Reconfigure existing build directories when changing the driver path.

The pinned Linux SwiftShader artifact has an executable-stack flag that modern
glibc rejects during `dlopen`. The flake's test-driver derivation copies the
cached ICD, clears this flag with pinned `patchelfUnstable`, and rewrites its
manifest. SwiftShader is a test dependency, absent from vkw's installed runtime
closure. The Windows test driver is rebuilt from the same pinned source.

## Cross-build Windows and run the Nix checks

The Microsoft SDK terms must have been accepted before using the explicit
`VKW_ACCEPT_MSVC_LICENSE=1` opt-in. The SDK fetch checks this through Nixpkgs'
`microsoftVisualStudioLicenseAccepted` setting. `--impure` lets the flake read
the opt-in; without it the Windows outputs are omitted.

```bash
VKW_ACCEPT_MSVC_LICENSE=1 nix build --impure \
  .#vkw-windows-msvc --out-link build/nix-windows
VKW_ACCEPT_MSVC_LICENSE=1 nix flake check --impure -L
```

The Windows output contains `bin/vkwrt.dll`, `lib/vkwrt.lib`, headers, and CMake
exports. Its install check cross-compiles and links `nix/tests` against that
installed package and inspects the PE imports. **That Nix check does not execute
the Windows consumer or unit tests.** The separate `tests` output retains
`vkw_unit_tests.exe`, `vkwrt.dll`, the Windows SwiftShader DLL/manifest, and a
relocatable CTest entry point. The first build also compiles SwiftShader's
bundled LLVM backend; subsequent builds reuse its cached output. Its recipe
provides SDK resource-header paths and native Clang on PATH for llvm-rc
preprocessing. Use the next procedure for runtime testing.

## Run the cross-compiled tests through WSL Windows interop

This procedure was verified on the Windows x64 host. It requires WSL Windows
interop to be enabled, the Microsoft Visual C++ Redistributable, and a Windows
Vulkan loader (`vulkan-1.dll`). The consumer needs no Vulkan device or rendering
capability. Keep its executable under the Windows-accessible `$REPO_ROOT`
checkout, such as a mounted Windows drive, so Windows can access it.

Run the actual Nix-built unit tests from the prepared WSL shell:

```bash
tests_pkg=$(VKW_ACCEPT_MSVC_LICENSE=1 nix build --impure --no-link --print-out-paths \
  '.#vkw-windows-msvc^tests')
mkdir -p build/wsl-cross-unit-tests
chmod -R u+w build/wsl-cross-unit-tests
cp -R --no-preserve=mode "$tests_pkg"/. build/wsl-cross-unit-tests/
nix develop --command ctest --test-dir build/wsl-cross-unit-tests \
  --output-on-failure --no-tests=error
```

This bundle runs all GoogleTest cases as one CTest test (`vkw.unit`). Its CTest
entry point selects the bundled SwiftShader manifest using a path relative to
the test's working directory (the bundle root). `WSLENV` forwards
`VK_DRIVER_FILES` to Windows without path translation. Keep the manifest beside
its driver DLL. The bundle contains no Linux libraries; its
GoogleTest is statically linked and uses the same `/MD` CRT as the runtime.
The native source-build CTest entry point lists individual cases.

For direct execution/filtering from PowerShell, initialize `REPO_ROOT` as above:

```powershell
$unitTestBin = Join-Path $env:REPO_ROOT 'build\wsl-cross-unit-tests\bin'
$env:VK_DRIVER_FILES = Join-Path $unitTestBin 'vk_swiftshader_icd.json'
& (Join-Path $unitTestBin 'vkw_unit_tests.exe') --gtest_filter=DeviceTest.*
if ($LASTEXITCODE -ne 0) { throw "Unit tests failed with exit code $LASTEXITCODE" }
```

To additionally rebuild and run the installed-consumer smoke test:

```bash
nix develop --command bash <<'BASH'
set -euo pipefail
cd "$REPO_ROOT"
export VKW_ACCEPT_MSVC_LICENSE=1

windows_pkg=$(readlink -f build/nix-windows)
toolchain=$(nix build .#vkw-windows-msvc.toolchain --impure --no-link --print-out-paths)
boost_dev=$(nix build --inputs-from . --no-link --print-out-paths 'nixpkgs#boost191^dev')
vulkan_headers=$(nix build --inputs-from . --no-link --print-out-paths nixpkgs#vulkan-headers)

# Use the cross compiler/sysroot without inherited host compiler flags.
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS
cmake -S nix/tests -B build/wsl-cross-tests -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE="$toolchain" \
  -Dvkw_DIR="$windows_pkg/lib/cmake/vkw" \
  -DBoost_NO_BOOST_CMAKE=ON \
  -DBoost_INCLUDE_DIR="$boost_dev/include" \
  -DVulkanHeaders_DIR="$vulkan_headers/share/cmake/VulkanHeaders"
cmake --build build/wsl-cross-tests --parallel 4
ctest --test-dir build/wsl-cross-tests --output-on-failure
BASH
```

The CMake test project copies `vkwrt.dll` beside `consumer.exe`. Linux CTest
launches that Windows executable through WSL interop. The pinned headers above
match the cross-build; no Linux object libraries are linked into the consumer.
If interop is unavailable, run the executable from Windows PowerShell with
`$env:REPO_ROOT` initialized to the checkout's Windows path as above:

```powershell
& (Join-Path $env:REPO_ROOT 'build\wsl-cross-tests\consumer.exe')
if ($LASTEXITCODE -ne 0) { throw "Consumer failed with exit code $LASTEXITCODE" }
```

The consumer checks the runtime version, SPIRV context creation/destruction,
and Vulkan-loader loading. Exit code 3 means the Vulkan loader could not be
loaded. These are smoke tests; they do not exercise GPU rendering. The runtime
procedure uses a Clang-built consumer. MSVC compiler interoperability can be
checked separately by building the same test project natively with MSVC against
the cross-built package and matching Boost/Vulkan headers.

To copy the package to ordinary Windows files rather than a WSL store symlink:

```bash
mkdir -p build/windows-package
cp -R build/nix-windows/. build/windows-package/
```

The copy is under `$REPO_ROOT/build/windows-package` in WSL, or
`$env:REPO_ROOT\build\windows-package` in PowerShell.

## Source-control and line-ending hygiene

- Preserve `flake.lock`; change the Nixpkgs revision and regenerate the lock
  together when deliberately updating dependencies.
- The Git-backed flake includes tracked source files. Ensure newly added source
  files are visible to Git before treating a flake check as verification of them.
- Limit enforced LF rules to the paths already listed in `.gitattributes`:
  `flake.nix`, `nix/package.nix`, and `nix/windows-msvc.nix` contain embedded Bash.
  Preserve existing line endings elsewhere; avoid repository-wide normalization.
- In this shared Windows/WSL checkout, repository-local `core.autocrlf=true`
  matches Windows Git. If WSL alone reports the whole repository modified,
  inspect Git's configuration before editing or normalizing source files.
