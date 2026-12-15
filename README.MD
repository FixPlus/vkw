# vkw

vkw is a C++20 wrapper for Vulkan on Linux and Windows. It simplifies resource
management and API setup while keeping Vulkan handles and functions accessible.
The project is a work in progress. See the [supported scope and evidence matrix](docs/supported-scope.md) for verified workflows and explicit limitations.

## Features

- RAII wrappers for Vulkan objects and resource lifetimes.
- Automatic function loading for Vulkan API versions and extensions.
- Helpers for device setup, features, extensions, and creation parameters.
- Direct access to Vulkan handles and entry points when needed.
- SPIR-V linking and reflection through SPIRV-Tools and SPIRV-Reflect.
- A shared runtime with a C ABI, alongside the C++ headers.

See [ownership, moves, threading and errors](docs/contracts.md) for API lifetime
contracts.

See [verification and release gates](docs/verification.md) for enforced CI,
platform distinctions and local negative controls.
See [incremental code quality](docs/code-quality.md) for the pinned formatting and warning gates,
and [sanitizers](docs/sanitizers.md) for repeatable native Linux ASan/UBSan/LSan checks.

## Build

Clone the project with its submodules:

```sh
git clone --recursive https://github.com/FixPlus/vkw.git
cd vkw
```

### Linux or WSL with Nix

Use Nix 2.27 or newer with flakes enabled and Git available in the Linux shell.
Nix supplies the build dependencies:

```sh
nix build .#vkw
```

The installed package is available through `result/`. To develop locally, run
`nix develop`, then use the CMake commands below.

### CMake on Linux or Windows

Install these dependencies first:

- A C++20 compiler: GCC 12+ or MSVC 19.44+.
- CMake 3.25+, Boost 1.91+, and Python 3.10+.
- [Vulkan SDK 1.4.328+](https://vulkan.lunarg.com/), including SPIRV-Tools and VMA.
- On Linux, development packages for the enabled [surface backends](docs/surface-backends.md) (Xlib and XCB by default).

On Windows, use a Visual Studio developer shell and set `VULKAN_SDK` to your SDK
installation. Then configure and build the library:

```sh
cmake -S . -B build/cmake -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build/cmake --config Release
```

The [reproducible compute and rendering examples](test/examples/README.md) verify
results using bundled shaders. To build them, add `-DVKW_ENABLE_EXAMPLE_BUILD=ON`
when configuring.

### Windows cross-build with Nix

On x86-64 Linux or WSL, you can build Windows x64 binaries with the MSVC ABI.
After accepting the [Microsoft SDK terms](https://visualstudio.microsoft.com/license-terms/mt644918/):

```sh
VKW_ACCEPT_MSVC_LICENSE=1 nix build --impure .#vkw-windows-msvc
```

To use the package from Windows, copy it into a Windows-accessible directory.
With the checkout on a Windows-mounted drive, run inside WSL:

```sh
mkdir -p build/windows-package
chmod -R u+w build/windows-package
cp -R --no-preserve=mode result/. build/windows-package/
```

This directory contains the DLL, import library, headers, and CMake package.
See [Windows tests in WSL](#windows-tests-in-wsl) below to run the test bundle.

## Test

With Nix, build and run the automated checks:

```sh
nix flake check -L
```

Nix supplies GoogleTest and SwiftShader, so these tests need no physical GPU.
For a local CMake build, install GoogleTest and provide a working Vulkan driver,
then enable and run the tests:

```sh
cmake -S . -B build/cmake -DBUILD_TESTING=ON
cmake --build build/cmake --config Release
ctest --test-dir build/cmake -C Release --output-on-failure
```

For GPU-free testing outside Nix, build or install
[SwiftShader](https://github.com/google/swiftshader) for your operating system.
When configuring CMake, set `VKW_TEST_SWIFTSHADER_ICD` to the full path of its
`vk_swiftshader_icd.json` file:

```sh
cmake -S . -B build/cmake -DBUILD_TESTING=ON -DVKW_TEST_SWIFTSHADER_ICD="FULL_PATH_TO/vk_swiftshader_icd.json"
```

Replace `FULL_PATH_TO` with the driver directory and keep the manifest beside
its matching driver library. Then build and run CTest as above.

### Windows tests in WSL

Nix cross-builds compile Windows tests without executing them. To run them,
keep the checkout on a Windows-mounted drive, enable WSL Windows interop, and
install the Windows Vulkan loader (`vulkan-1.dll`) and Microsoft Visual C++
Redistributable. The test bundle includes SwiftShader, so no GPU is needed.

From the checkout in WSL, after accepting the Microsoft SDK terms above:

```sh
tests_pkg=$(VKW_ACCEPT_MSVC_LICENSE=1 nix build --impure --no-link --print-out-paths \
  '.#vkw-windows-msvc^tests')
mkdir -p build/wsl-cross-unit-tests
chmod -R u+w build/wsl-cross-unit-tests
cp -R --no-preserve=mode "$tests_pkg"/. build/wsl-cross-unit-tests/
nix develop --command ctest --test-dir build/wsl-cross-unit-tests \
  --output-on-failure --no-tests=error
```

Keep the bundle's files together; CTest selects the included driver
and launches the Windows executable through WSL interop.

## Install

Nix builds already provide an installed package in `result/`. For CMake builds,
install to a directory of your choice, for example:

```sh
cmake --install build/cmake --config Release --prefix "$PWD/build/install"
```

Applications need the vkw runtime and a Vulkan loader/driver. On Windows, place
`vkwrt.dll` beside your executable and install the Microsoft Visual C++
Redistributable.

## Use in your project

Set `CMAKE_PREFIX_PATH` to the full installation path (`build/install` above,
or `result` in a Nix environment), then link the exported CMake target:

```cmake
cmake_minimum_required(VERSION 3.25)
project(hello_vkw LANGUAGES CXX)

find_package(vkw CONFIG REQUIRED)
add_executable(hello main.cpp)
target_link_libraries(hello PRIVATE vkw::vkwrt)
```

For example, `main.cpp` can load Vulkan and print its API version:

```cpp
#include <iostream>
#include <vkw/Library.hpp>

int main() {
    const vkw::Library library;
    std::cout << "Vulkan " << library.instanceAPIVersion() << '\n';
}
```
