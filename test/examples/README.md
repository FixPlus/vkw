# Reproducible examples

All examples use checked-in SPIR-V and shared wrapper workflows; they need no
shader file, network download, runtime compiler or interactive input. They check
results and return nonzero on failure. Shared helpers live in test/workflows and
fixtures in test/fixtures, which are part of a fresh recursive checkout.

From the repository root:

```
nix develop --command cmake -S . -B build/examples -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DVKW_ENABLE_EXAMPLE_BUILD=ON
nix develop --command cmake --build build/examples --parallel 4
nix develop --command build/examples/test/examples/compute
nix develop --command build/examples/test/examples/offscreen_render build/offscreen.ppm
```

Normal runs use normal Vulkan driver discovery. For an explicit pinned CPU run:

```
nix develop --command bash -c 'VK_DRIVER_FILES="$VKW_TEST_SWIFTSHADER_ICD" build/examples/test/examples/compute'
nix develop --command bash -c 'VK_DRIVER_FILES="$VKW_TEST_SWIFTSHADER_ICD" build/examples/test/examples/offscreen_render build/offscreen.ppm'
```

`compute` verifies 64 uint32_t values using factor 5/bias 11 and prints the first
eight (96 101 116 141 176 221 276 341). `offscreen_render` checks depth occlusion
and saves an 8x8 P6 PPM: red triangle, black background. It uses RGBA8 UNORM/D32
and a graphics/compute queue. `hello_world` prints loader/runtime/device details
and checks the embedded compute module's entry point. The Linux flake's examples
check builds and runs all three with SwiftShader. Enabling tests does not change
an application's driver selection.

For an installed package, configure `cmake -S test/examples -B build/installed-examples
-Dvkw_DIR=PREFIX/lib/cmake/vkw`, then build. No GoogleTest is required. Native
Windows/MSVC users select a Visual Studio generator, build Release (/MD), and
provide matching Boost/Vulkan headers as in AGENTS.md. DLLs are copied beside
the executables automatically; fixtures are embedded.

The same standalone project can be cross-built with the Nix toolchain from
`vkw-windows-msvc.toolchain`, the installed Windows package and matching header
paths using the AGENTS.md installed-consumer procedure (substitute
`-S test/examples`). Run the resulting .exe files on Windows with a Windows
Vulkan loader and VC++ Redistributable. To choose the bundled test driver in
PowerShell, set VK_DRIVER_FILES to the absolute Windows path of its
vk_swiftshader_icd.json, keeping that manifest beside its driver DLL.
