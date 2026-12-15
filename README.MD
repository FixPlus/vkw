# vkw

vkw - Vulkan API Wrapper. It is lightweight C++ wrapper over Vulkan library. This project is work in progress.

## Prerequisites

* Compiler: gcc 12.0+ / msvc 19.44 (core c++20 minimum)
* CMake: 3.30+
* Boost: 1.91+
* Python 3.10+
* Vulkan SDK 1.4.328+: https://vulkan.lunarg.com/
* GoogleTest CMake package (when `BUILD_TESTING=ON`, the default)

Older versions of components may work, but are not tested with.

## Download & Build

First, install all dependencies listed above.

### bash:

```bash
git clone https://github.com/FixPlus/vkw.git --recursive
cd vkw
cmake -B build -S .
cmake --build build
cmake --install build
```

### IDEs and other platforms:

Open it as a cmake project and follow instructions from your IDE.

## Nix builds on Linux

The flake exposes `packages.<system>.vkw` (also `default`), `devShells.<system>.default`,
installed-consumer checks, and `overlays.default`. Supported build systems are
`x86_64-linux` and `aarch64-linux`; these describe CPU/OS combinations, not separate
Linux distributions. Install Nix with flakes enabled on your distribution and use
Nix 2.27 or newer for automatic Git submodule fetching. Git must also be on PATH
inside the Linux environment; a Windows Git installation alone does not provide
it inside WSL. If flakes are disabled, add
`--extra-experimental-features "nix-command flakes"` to the Nix commands below.

```bash
git submodule update --init --recursive
nix build .
nix flake check -L
nix develop
# Inside the development shell:
cmake -S . -B build/nix -G Ninja
cmake --build build/nix
ctest --test-dir build/nix --output-on-failure --no-tests=error
```

The Git-backed flake includes files known to Git; make new test sources visible
to Git before verifying them with Nix. Nixpkgs is pinned to a full revision in
`flake.nix`, including Boost 1.91 and compatible Vulkan tools. `flake.lock` records the verified Nixpkgs content hash; retain it for releases.
To update dependencies, change the Nixpkgs revision and regenerate the lock file.
The x86-64 Linux package, both installed-consumer configurations, and a development
shell build with examples passed in WSL NixOS. ARM64 outputs passed evaluation with
`nix flake check --all-systems --no-build`; ARM64 binaries have not been built or run.
Nix files use LF line endings through `.gitattributes`, because CRLF inside Nix
strings otherwise becomes invalid POSIX shell code in build/check phases.

To consume this library from another flake, use the Git source (with its submodule)
and add `vkw.packages.${system}.vkw` to the application's `buildInputs`, or use the
overlay. For example, the input URL is `git+https://github.com/FixPlus/vkw`.
The package accepts `enableExceptions`, `enableReferenceGuard`, and `enableTests`
through `.override`. Tests are enabled by default.
The development shell provides dependencies; pass the matching `VKW_ENABLE_*` CMake
options explicitly when developing a non-default configuration.

The result contains the runtime, public/generated headers, and `vkw::vkwrt` CMake
export. Its dependencies live in `/nix/store`; distribute the Nix store closure or
use a binary cache. Copying `result/lib` alone does not produce a portable system
package or a `.deb`/`.rpm`. A Nix package can run across distributions with Nix;
it does not require the distributions to supply the same Boost or C++ runtime.
Vulkan still needs a compatible host GPU driver/ICD. On non-NixOS distributions,
host graphics integration must be tested separately. The loader itself is included
in the Nix dependency closure and has an explicit runtime search path for `dlopen`.

## Windows MSVC ABI cross-build from Linux

Windows x64 binaries can be built on an x86-64 Linux host with Clang's MSVC ABI.
This uses native Linux `clang-cl`, `lld-link`, and LLVM tools with the Microsoft
STL/CRT and Windows SDK supplied by Nixpkgs' pinned `windows.sdk`/`xwin` recipe.
It does not require Nix to run on Windows. The standard Nixpkgs MSVC cross-stdenv
is still [under development](https://github.com/NixOS/nixpkgs/issues/429679), so
`nix/windows-msvc.nix` configures this project's toolchain and dependencies directly.

Read and accept the [Microsoft Software License Terms](https://visualstudio.microsoft.com/license-terms/mt644918/)
before opting in. The SDK fetch checks Nixpkgs' `microsoftVisualStudioLicenseAccepted`
setting. Setting `VKW_ACCEPT_MSVC_LICENSE=1` enables that setting for this build;
`--impure` lets Nix read this explicit opt-in. Without it, the Windows outputs
are omitted and Linux builds do not fetch or accept the SDK.

```bash
# Run on x86_64-linux, after accepting Microsoft's terms:
VKW_ACCEPT_MSVC_LICENSE=1 nix build --impure .#vkw-windows-msvc
# Check both Linux packages and the Windows cross-build:
VKW_ACCEPT_MSVC_LICENSE=1 nix flake check --impure -L
```

The output is `packages.x86_64-linux.vkw-windows-msvc`, containing `bin/vkwrt.dll`,
`lib/vkwrt.lib`, headers, and the CMake package. This is a Release build using `/MD`;
end users need the matching Microsoft Visual C++ Redistributable. SPIRV-Tools is
rebuilt for Windows with the same compiler/CRT and linked statically into the DLL.
Boost, Vulkan-Headers, and VMA supply only platform-independent headers. No Linux
object libraries are linked into the Windows artifact. Target binaries are not
processed by Linux ELF fixup/strip hooks. LLD uses `/Brepro` for deterministic PE
output.

The build cross-links an installed consumer executable and prints the DLL's PE
headers/imports. The Nix build sandbox does not execute Windows programs. The
full cross-build and consumer cross-link passed in WSL NixOS. The resulting DLL/import library also
passed the installed-consumer test when compiled with MSVC 19.44 and run on Windows.
GPU rendering and driver integration are not covered by these checks. Windows ARM64
and Debug cross-builds are not exposed. Clang targets the MSVC ABI; it does not run
Microsoft's `cl.exe`.

## Unit tests

CMake's `BUILD_TESTING` option defaults to `ON`. Supply an installed GoogleTest
CMake package (`GTest_DIR` or `CMAKE_PREFIX_PATH` if needed), or use `nix develop`,
which supplies it automatically. Set `-DBUILD_TESTING=OFF` for a library-only
build. Tests link `GTest::gtest_main` privately; consumers of the installed vkw
package do not need GoogleTest.

```bash
nix develop --command cmake -S . -B build/nix -G Ninja -DCMAKE_BUILD_TYPE=Debug
nix develop --command cmake --build build/nix --parallel 4
nix develop --command ctest --test-dir build/nix --output-on-failure --no-tests=error
```

Add `TEST` cases in `test/unit` and list new sources on `vkw_unit_tests` in its
`CMakeLists.txt`. CTest discovers individual cases using
[`gtest_discover_tests`](https://cmake.org/cmake/help/latest/module/GoogleTest.html)
with `DISCOVERY_MODE PRE_TEST`, so compilation never runs target executables.
Use `ctest --test-dir build/nix -L unit --output-on-failure` to run unit tests.
For Visual Studio builds, add `-C Release` to the CTest command.

The starter `LibraryTest.InitializesWithDefaultLoader` constructs `vkw::Library`
and queries the loader's API version. It requires a working Vulkan loader,
but creates no instance/device and needs no physical GPU. Linux `nix build` and
`nix flake check -L` run this suite in the package's `checkPhase`. The flake checks
cover both default options and exceptions disabled/reference guard enabled,
alongside the existing installed-consumer smoke tests.

The Windows cross-build compiles GoogleTest with the same MSVC-ABI toolchain
and `/MD` CRT, but does not execute target binaries in Nix's build sandbox. Its
separate `tests` output contains a runnable unit-test bundle. From WSL, with the
checkout on a Windows-accessible drive and Windows interop enabled:

```bash
tests_pkg=$(VKW_ACCEPT_MSVC_LICENSE=1 nix build --impure --no-link --print-out-paths \
  '.#vkw-windows-msvc^tests')
mkdir -p build/wsl-cross-unit-tests
cp -R "$tests_pkg"/. build/wsl-cross-unit-tests/
nix develop --command ctest --test-dir build/wsl-cross-unit-tests \
  --output-on-failure --no-tests=error
```

This bundle runs the full GoogleTest suite as one CTest test. For individual
case filtering, invoke `build/wsl-cross-unit-tests/bin/vkw_unit_tests.exe` with
`--gtest_filter=LibraryTest.*`. Windows must provide `vulkan-1.dll` and the
Microsoft Visual C++ Redistributable. See [AGENTS.md](AGENTS.md) for WSL setup
and the additional installed-consumer cross-test procedure.

### Testing Vulkan devices without a GPU

The normal Vulkan loader can load a test driver: set `VK_DRIVER_FILES` to the
absolute path of its ICD JSON manifest. This overrides normal driver discovery;
`VK_ICD_FILENAMES` is the deprecated equivalent. The manifest names the driver's
shared library. See the [loader driver interface](https://github.com/KhronosGroup/Vulkan-Loader/blob/main/docs/LoaderDriverInterface.md#overriding-the-default-driver-discovery).

[Khronos Vulkan-Tools' mock ICD](https://github.com/KhronosGroup/Vulkan-Tools/tree/main/icd)
is a suitable next fixture for device enumeration, capability handling, and
resource creation/destruction tests through the real loader. Its documented
baseline is a null driver with a fixed simulated device configuration. It does
not execute shaders or produce rendering results; its README lists call/parameter
expectation tracking as future work, so it is not a GoogleMock replacement.
Build the `VkICD_mock_icd` target from a Vulkan-Tools revision matching the test
headers and retain its generated `VkICD_mock_icd.json` beside the driver library.
For Linux, after building that ICD:

```bash
VK_DRIVER_FILES="$MOCK_ICD_DIR/VkICD_mock_icd.json" \
  nix develop --command ctest --test-dir build/nix --output-on-failure
```

`MOCK_ICD_DIR` must be an absolute path to the mock driver's output directory.
Windows tests need a Windows-built ICD DLL and a Windows manifest path; a Linux
`.so` cannot be used by a Windows executable. When launching from WSL, forward
`VK_DRIVER_FILES` using `WSLENV`'s `/p` translation, or set it in PowerShell before
running the test executable. The current starter test does not require this ICD;
packaging and exercising the mock driver is future work.

For tests that check actual shader or image results, consider
[SwiftShader](https://github.com/google/swiftshader), a CPU Vulkan implementation
available on Linux and Windows, selected through its `vk_swiftshader_icd.json`.
For narrowly controlled symbol/failure tests, the existing
`vkw::VulkanLibraryLoader` injection interface can supply a fake
`vkGetInstanceProcAddr` directly; that approach bypasses the system loader/ICD
and tests a different boundary.

## Building directly on Windows with MSVC

A Windows build remains useful for native runtime and MSVC consumer validation:

```powershell
cmake -S . -B build/msvc -G "Visual Studio 17 2022" -A x64 -DBoost_ROOT=C:/path/to/boost_1_91_0
cmake --build build/msvc --config Release
cmake --install build/msvc --config Release --prefix build/package-msvc
```

Install the Vulkan SDK and set `VULKAN_SDK` first. The SDK's SPIRV-Tools libraries
must match the MSVC architecture and CRT configuration. CMake's default dynamic
CRT selects `/MD` for Release and `/MDd` for Debug; use matching dependencies if
overriding `CMAKE_MSVC_RUNTIME_LIBRARY`. Ship the Release DLL/import library/headers
and arrange the matching Microsoft Visual C++ Redistributable for end users.
Build and install Debug separately when distributing development artifacts.

## CMake packaging notes

Vulkan-Headers' CMake config is preferred, so a header-only installation works
without a Vulkan loader/import library at build time; LunarG SDKs fall back to
`FindVulkan`. The package integration uses target include paths, C++20 requirements,
platform definitions, and dependency targets so `find_package(vkw CONFIG REQUIRED)` works
without adding SDK paths manually. Disabled `VKW_ENABLE_*` options leave their
preprocessor definitions unset. SPIRV-Tools' exported targets are preferred; SDKs
without discoverable configs use individually located Release/Debug libraries.
VMA's public header is installed to match the implementation built into `vkwrt`.

When dependencies are split across prefixes, set these cache variables:

- `VULKAN_REGISTRY_LOCATION`: directory containing `vk.xml` from Vulkan-Headers.
- `VULKAN_LAYER_DESC_LOCATION`: directory of Vulkan layer JSON manifests, including
  `VkLayer_khronos_validation.json` when using `Validation.hpp`.
- `VKW_VMA_INCLUDE_DIR`: directory containing `vk_mem_alloc.h`, if not discovered.

The flake supplies the first two paths explicitly; a LunarG SDK remains the default
for ordinary Windows builds. Generators depend on their XML/JSON inputs and write
through a CMake runner instead of shell redirection. Layer ordering is deterministic.
Core and constructor generators combine the split base/compute/graphics records
in newer Vulkan registries. The installed config requires Vulkan headers at least
as new as those used to generate the package's declarations.

Further CMake/API improvements to consider: make Xlib/XCB/Wayland selection explicit
rather than always enabling both X11 backends on Linux. `Surface.hpp` currently uses
an `#elif` chain, so enabling both Xlib and XCB exposes only the Xlib constructor.
The existing runtime implements Windows/Linux loaders; macOS needs a loader
implementation before adding a Darwin flake output. Linux checks compile and load
the runtime without a GPU; rendering and driver integration need separate testing.

## Usage

### Import in cmake projects

Use find package

```cmake
find_package(vkw <version>)
```

Link your project to it:

```cmake
target_link_libraries(<target name> PUBLIC vkw::vkwrt)
```

### Use in code

API is divided in a few headers, you can include what you need and use:

```c++
#include <vkw/Library.hpp>

int main(){
    auto lib = vkw::Library();
    std::cout << "Loaded vulkan: " << lib.instanceAPIVersion() << "\n";
}
```

## Features

* ### Dynamic vulkan loader
    No hard linking to system vulkan loader (just like in volk). Symbols are fetched according to requested API version. Drivers symbols are fetched directly from driver, skipping instance level dispatch. Extensions and layer's symbols are fetched automatically when used.
* ### RAII encapsulated vulkan objects
    All objects are wrapped in unique_ptr like structures that manage objects' lifetime.
* ### Reduced boiler-plate code
    Vulkan countless structure filling routines are wrapped into methods with easy api.
* ### Extendability
    Although this library encapsulates many manual work with Vulkan C API, it still exposes it for users to extend current implementation by writing new derived classes and methods using C API.
* ### Embedded SPIRV-Link and SPIRV-Reflect
    Tools for linking and inspecting spirv shader modules are included in this library api, allowing to build and manage shader libraries.
* ### C ABI shared library
    Majority of this library's code is c-plus-plus headers, however some functionality requires to be wrapped into shared library. It's binary interface is full C ABI and it can be safely re-used and distributed. 