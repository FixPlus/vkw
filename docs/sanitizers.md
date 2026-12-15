# Native Linux sanitizers

ASan/UBSan are an explicit opt-in, with ASan stack-use-after-scope instrumentation,
stack-use-after-return detection and LeakSanitizer enabled by the gate. Run in
the prepared NixOS WSL shell:

```bash
nix develop --command python3 scripts/ci/sanitizers.py
```

The gate configures ignored build/ci/sanitizers as Debug, exceptions enabled,
reference guard enabled and headless. It instruments vkwrt (owned runtime, VMA
and bundled SPIRV-Reflect), all unit/workflow code, examples and a separately
compiled installed consumer. Compile and link flags are applied privately to
these targets; exported usage requirements contain no sanitizer flags. The
package config reports vkw_SANITIZERS_ENABLED so this test consumer can require
an explicitly matching opt-in. Ordinary builds and installs default to OFF.

Logs live under build/ci/sanitizers/logs and CI uploads them on failure. Four
separate executables must fail with precise diagnostics for heap use-after-free,
stack use-after-scope, an invalid shift and a leaked allocation. The production
suite must pass first; expected failing controls do not replace library tests.

For manual development configure -DVKW_ENABLE_SANITIZERS=ON on a separate Linux
build and enable the same option on separately built test consumers. Main
executables need matching instrumentation at link time so ASan loads first.
The helper accepts native Linux GCC/Clang and rejects cross/Windows builds.
Current executed evidence uses the pinned GCC toolchain; this is not Windows
sanitizer or ARM64 runtime evidence.

SwiftShader and its LLVM backend, SPIRV-Tools, the Vulkan loader, C++ runtime and
other Nix dependencies are prebuilt and uninstrumented. Passing the gate does
not establish sanitizer coverage of those libraries, presentation or hardware
integration. The selected GCC potential-uninitialized compiler diagnostic is
informational as documented in code-quality.md; no runtime sanitizer report is
suppressed. Fatal-policy tests use subprocesses and callbacks may terminate
without unwinding; recoverable/normal paths still run leak checking.

The pinned SPIRV-Reflect 88e7d79 source passed null pointers to memcpy for empty
resource-access lists and unnamed descriptors. UBSan reproduced this in the
existing specialization/compute workflows. The build prepares a copy with two
count guards using scripts/prepare_spirv_reflect.py, consistently on Linux and
Windows. The submodule stays pristine, the replacement script rejects changed
upstream code patterns, and the prepared implementation remains fully
instrumented. No sanitizer category is disabled for this dependency.

The undefined-behavior control uses a shift by the type's bit width. Nix's GCC
hardening enables wrapping signed arithmetic, so signed addition overflow is not
a suitable detection control under those compiler semantics. The shift control
is independent of that wrapping policy; the gate preserves toolchain hardening.
