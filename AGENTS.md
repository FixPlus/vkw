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
The native source-build CTest entry point lists individual cases. It also runs
the host-side `vkw.generator.feature-map` Python test for synthetic registry
records. The cross bundle executes the GoogleTest cases; it does not require
Python or execute that host-side generator test on Windows.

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

## Nix packaging and consumption

- `flake.nix` exposes `packages.<system>.vkw` (also `default`),
  `devShells.<system>.default`, installed-consumer checks, and `overlays.default`.
  The systems `x86_64-linux` and `aarch64-linux` describe CPU/OS combinations;
  they are not separate Linux distributions.
- To consume vkw from another flake, use the input URL
  `git+https://github.com/FixPlus/vkw` and add
  `inputs.vkw.packages.${system}.vkw` to the application's `buildInputs`, or use
  the overlay. Nix 2.27+ and Git are required for automatic submodule fetching.
- The Linux package accepts `enableExceptions`, `enableReferenceGuard`, and
  `enableTests` through `.override`. Tests default to enabled. The development
  shell supplies dependencies; pass matching `VKW_ENABLE_*` CMake options when
  developing non-default configurations.
- Nixpkgs is pinned to a full revision in `flake.nix`, including Boost 1.91 and
  compatible Vulkan tools. Keep `flake.lock` for reproducible builds and update
  the URL revision and lock together when changing dependencies.
- Linux packages contain the runtime, public/generated headers, and the
  `vkw::vkwrt` CMake export. Their dependencies live in `/nix/store`; distribute
  the store closure or use a binary cache. Copying `result/lib` alone does not
  create a portable system package or a `.deb`/`.rpm`.
- Applications using a host GPU still need a compatible host driver/ICD.
  Verify graphics integration separately on non-NixOS distributions. The
  Vulkan loader is in the Nix dependency closure; `postFixup` adds its RPATH
  because `dlopen("libvulkan.so.1")` is invisible to automatic ELF dependency
  discovery. The package check sets `LD_LIBRARY_PATH` before that fixup runs.

## Windows toolchain and native MSVC notes

The cross-build uses native Linux `clang-cl`, `lld-link`, and LLVM tools with
Microsoft's SDK/STL/CRT from the pinned Nixpkgs `windows.sdk`/`xwin` recipe.
`nix/windows-msvc.nix` configures the project's toolchain and dependencies
explicitly; see the [Nixpkgs MSVC cross-stdenv tracking issue](https://github.com/NixOS/nixpkgs/issues/429679).
Clang targets the MSVC ABI; it does not execute Microsoft's `cl.exe`, and Nix
itself does not need to run on Windows. Windows ARM64 and Debug cross-builds
are not exposed.

The license opt-in enables Nixpkgs' `microsoftVisualStudioLicenseAccepted`.
Without the opt-in and `--impure`, Windows outputs are omitted; pure Linux
builds do not fetch or accept the Microsoft SDK. The permitted unfree packages
are scoped to the SDK fetch. The terms are linked in the README.

SPIRV-Tools is rebuilt for Windows with the same compiler/CRT and linked
statically into `vkwrt.dll`. Boost, Vulkan-Headers, and VMA contribute only
platform-independent headers. Linux object libraries are never linked into
Windows artifacts. Linux ELF fixup/strip hooks are disabled for target binaries;
LLD uses `/Brepro` for deterministic PE output.

For a native MSVC build, set `BOOST_ROOT` to a Boost 1.91+ installation and
`VULKAN_SDK` to the SDK, then run from the checkout in a developer shell:

```powershell
cmake -S . -B build/msvc -G "Visual Studio 17 2022" -A x64 `
  -DBoost_ROOT="$env:BOOST_ROOT" -DBUILD_TESTING=OFF
cmake --build build/msvc --config Release
cmake --install build/msvc --config Release --prefix "$env:REPO_ROOT/build/package-msvc"
```

Initialize `REPO_ROOT` as described above. For tests, provide GoogleTest and
reconfigure with `BUILD_TESTING=ON`; add `-C Release` to CTest commands for a
Visual Studio build. The SDK's SPIRV-Tools libraries must match the architecture
and CRT configuration. Native CMake defaults to `/MD` for Release and `/MDd`
for Debug; match all dependencies if overriding `CMAKE_MSVC_RUNTIME_LIBRARY`.
Build/install Debug separately from Release. End users need the matching
Microsoft Visual C++ Redistributable.

## CMake dependency and export details

- Vulkan-Headers' CMake config is preferred, allowing a header-only Vulkan
  installation at build time. LunarG SDKs fall back to `FindVulkan`.
- Public targets carry include paths, C++20 requirements, platform definitions,
  and dependency targets. Disabled `VKW_ENABLE_*` options leave their
  preprocessor definitions unset. Installed consumers should use
  `find_package(vkw CONFIG REQUIRED)` and link `vkw::vkwrt`.
- SPIRV-Tools' exported targets are preferred. SDKs without discoverable configs
  use individually located Release/Debug libraries. VMA's public header is
  installed to match the implementation built into `vkwrt`.
- GoogleTest links privately to the unit-test executable. It is not fetched at
  configure time and is not required by consumers of the installed library.
  [`gtest_discover_tests`](https://cmake.org/cmake/help/latest/module/GoogleTest.html)
  uses `DISCOVERY_MODE PRE_TEST` to avoid executing target binaries during a
  cross-build.

For dependencies split across prefixes, these cache variables locate generator
inputs and headers:

| Variable | Value |
| --- | --- |
| `VULKAN_REGISTRY_LOCATION` | Directory containing Vulkan-Headers' `vk.xml`. |
| `VULKAN_LAYER_DESC_LOCATION` | Vulkan layer JSON directory; include `VkLayer_khronos_validation.json` when using `Validation.hpp`. |
| `VKW_VMA_INCLUDE_DIR` | Directory containing `vk_mem_alloc.h`. |

The flake supplies registry/layer paths explicitly; a LunarG SDK remains the
default for ordinary Windows builds. Generators depend on their XML/JSON inputs
and write through a CMake runner instead of shell redirection. Layer ordering
is deterministic. Core/constructor generators combine the split
base/compute/graphics records in newer Vulkan registries. The installed config
requires Vulkan headers at least as new as those used to generate declarations.

Linux surface backends are selected explicitly with `VKW_ENABLE_XLIB` and
`VKW_ENABLE_XCB`; both default ON on Linux. Either one or neither (headless) may
be selected independently. Wayland is rejected explicitly. See
`docs/surface-backends.md`. The runtime implements Windows/Linux loaders; macOS
needs a loader implementation and platform support before adding a Darwin output.

## Test-driver capabilities and verification scope

The pinned SwiftShader source is revision
`3d536c0fc62b1cdea0f78c3c38d79be559855b88` (Nixpkgs version `2025-10-15`).
[SwiftShader](https://github.com/google/swiftshader) implements Vulkan 1.3 on the
CPU, including real shader execution. Linux and Windows tests use that same
source revision. Select it with the loader's
[`VK_DRIVER_FILES` override](https://github.com/KhronosGroup/Vulkan-Loader/blob/main/docs/LoaderDriverInterface.md#overriding-the-default-driver-discovery);
Windows executables require a Windows DLL and manifest, rather than a Linux
`.so`. Keep manifests pointing to their matching libraries and reconfigure
CMake's cached driver path when changing installations.

Shader/image tests execute on SwiftShader without GPU access and request its
supported capabilities. Hardware-specific features, presentation,
and host graphics integration need separate coverage. For targeted API failure
injection, `vkw::VulkanLibraryLoader` can supply fake entry points directly.
[Khronos' mock ICD](https://github.com/KhronosGroup/Vulkan-Tools/tree/main/icd)
is another option for testing API behavior without shader execution.

Previously verified in this workspace:

- Linux x86-64 Nix checks, unit tests, and installed-consumer tests in both
  default and exceptions-disabled/reference-guard-enabled configurations.
- A Nix development-shell build with examples, and development-build CTest.
- The Windows MSVC-ABI cross-build, installed-consumer cross-link, and unit
  tests with bundled SwiftShader through WSL interop and native Windows CTest.
- MSVC 19.44 compilation and execution of an installed consumer linked to the
  cross-built runtime/import library.
- ARM64 output evaluation only; ARM64 binaries have not been built or run.

The unit suite covers loader/dispatch failures, allocation and create-info
lifetimes, wrapper buffer transfers, compute/specialization results, offscreen
color/depth readback, Vulkan 1.3 dynamic rendering, allocation statistics and
linear staging-image row-pitch transfers. Graphics/recorder limits and typed
feature-record versions have positive/rejection regressions. See
`docs/supported-scope.md` for precise evidence and remaining workflow limits.

## Repeatable quality and sanitizer gates

From the same prepared Git-enabled Nix shell:

```bash
nix develop --command python3 scripts/ci/format.py --check
nix develop --command python3 scripts/ci/format.py --self-test
nix develop --command python3 scripts/ci/warning_control.py
nix develop --command python3 scripts/ci/sanitizers.py
```

Formatting checks an explicit owned-file baseline using pinned clang-format.
Selected warning errors are private to owned targets and API probes. The native
Linux sanitizer gate uses a separate headless Debug build with exceptions and
reference guard enabled. It runs all unit/workflow tests, examples and a matching
instrumented installed consumer, then requires four precise detection controls.
Default builds/install interfaces carry no sanitizer flags. ARM64 and Windows
sanitizer execution are not claimed. See `docs/code-quality.md` and
`docs/sanitizers.md` for scope, logs and manual opt-in.

The pinned SPIRV-Reflect submodule stays pristine. The build prepares a source
copy with two empty-range memcpy guards through
`scripts/prepare_spirv_reflect.py`; the sanitizer gate verifies unnamed/empty
resource workflows with instrumentation still enabled.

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


## Core/synchronization validation regression gate

Linux Nix packages run the valid-workflow validation gate in both runtime option
configurations. For a development build, configure `-DVKW_TEST_VALIDATION=ON`,
then run `ctest --test-dir build/nix-dev -L validation --output-on-failure --no-tests=error`
through `nix develop --command`. The dev shell supplies the pinned layer directory
and ICD. Missing prerequisites fail configuration/setup. Two isolated negative
controls require actual core and synchronization diagnostics and failed test
processes. Failure-injection tests remain separate; applications/examples do not
enable validation by default. See `docs/verification.md` for scope and commands.
