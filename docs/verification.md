# Verification and release gates

`.github/workflows/checks.yml` runs Linux x86-64 package, public-header/template,
unit and installed-consumer checks for pull requests and pushes. The flake pins
Nixpkgs, tools, SwiftShader and submodules. Runtime tests assert SwiftShader CPU
driver selection; the four API option combinations are compiler checks.
`nix flake check --all-systems --no-build` evaluates ARM64; it does not execute it.

CI uses `set -euo pipefail` around logged commands and bounded job timeouts.
Logs are uploaded even on failure. `scripts/ci/negative_controls.py PREFIX`
adds a deliberately invalid header to the same API checker and a failing CTest
case in ignored build/ci. It fails unless both errors propagate through the same
pipefail/tee pattern used in CI. Run it from `nix develop --command python3 ...`.

The conditional Windows job requires repository variable
`VKW_MSVC_LICENSE_ACCEPTED=1`, set by a maintainer after accepting Microsoft's
SDK terms. It enables the existing explicit license opt-in. An absent variable
omits that gate; it does not establish Windows release verification. Cross-link
success does not establish execution. The job publishes the relocatable test
bundle; it keeps the Release /MD compiler, runtime and GoogleTest configuration.

Before a release, run every Windows procedure in [AGENTS.md](../AGENTS.md):

1. Cross-build the installed package and tests output with the accepted-license
   opt-in, then copy both under build/ on the Windows-accessible checkout.
2. Run the tests bundle with its Windows SwiftShader manifest, through WSL
   interop or directly in PowerShell. A loader and matching VC++ Redistributable
   are required. If WSL launch is denied, use native Windows execution.
3. Cross-build and execute the installed multi-file consumer.
4. From an MSVC developer shell, configure nix/tests against that cross-built
   package with matching Boost/Vulkan headers and /MD; build Release and run
   CTest with `-C Release`. Keep its build tree separate from cross builds.

Record each outcome separately: Linux execution, ARM64 evaluation, Windows
compile/link, Windows execution and native MSVC consumption. If a required
platform is unavailable, the release gate remains pending. Hosted CI has not
run until these local commits are pushed; local checks provide current evidence.
The original audit did not measure line coverage.

The same Linux CI job enforces the pinned [format/warning baseline](code-quality.md)
and the [native sanitizer gate](sanitizers.md). Their negative controls prove
that malformed formatting, compiler warnings and sanitizer findings fail their
respective checks. Sanitizer logs name the instrumented scope; default package
interfaces remain uninstrumented.

CTest also runs `vkw.generator.feature-map`, a host Python regression covering
exact typed records, Vulkan/Vulkan SC filtering, boolean members and actionable
missing-record errors. The Windows runtime bundle contains GoogleTest cases,
not a Python runtime; generator tests run on the Linux build host.
[Graphics/feature limits](graphics-and-features.md) and
[linear staging images](staging-images.md) describe the final bounded contracts.

## Earlier R01-R27 closure on 2026-12-16

The earlier refactor was checked locally with the pinned dependencies. These
results predate R28-R34; its pixel tests did not detect the subsequently reproduced
legacy synchronization hazard:

| Gate | Result |
| --- | --- |
| Linux x86-64 | Full Debug build (API probes/examples/tests), 59 CTest entries; Release default (59) and exceptions-off/guard-on (62) entries. All flake package, installed-consumer, four API option combinations and Xlib/XCB/headless checks pass. |
| Linux sanitizers | Guarded ASan/UBSan/LSan: 62 CTest entries, all 3 examples and installed consumer pass; all 4 detection controls detect their intended defects. |
| Windows x64 Release | MSVC-ABI cross-build/import checks, all 58 GoogleTest cases through native bundle CTest, Clang installed consumer and all 3 standalone examples pass. |
| Native MSVC 19.44 | All 53 installed headers/API probes compile; a fresh multi-TU consumer rebuild and execution pass against the actual cross-built package. |
| Quality/evaluation | Formatting and LF/CRLF controls, GCC/Clang/MSVC warning controls, API/CTest failure propagation, reproducible shaders and actionlint pass. ARM64 outputs evaluate; no ARM64 binaries were built or run. |

Logs remain under ignored build/final-*, build/r27-* and
build/ci/sanitizers/logs. The original MSVC staging-conversion failure is retained
in build/r26-msvc-before-conversion-fix.log; its explicit conversion and API
regressions are part of R26. These are local results; hosted CI awaits a push.
[Supported scope](supported-scope.md) and E01-E08 retain their stated limits.


## Core and synchronization validation gate

Linux Nix packages with tests enabled run `vkw.validation.workflows` and
`vkw.validation.negative-control` in both default and exceptions-off/guard-on
configurations. The pinned layer is test-only. CTest explicitly selects the pinned
SwiftShader ICD and Khronos layer directory. Test fixtures request the layer and
debug-utils extension, attach SYNCHRONIZATION_VALIDATION through the instance
creation pNext chain and capture errors both during creation and subsequent calls.
A missing layer/extension/ICD fails setup; no unvalidated fallback is accepted.
The callback counts errors atomically, prints diagnostics for fatal-mode failures,
and safely copies them under a mutex,
and returns without throwing. Fixture teardown reports errors after device
cleanup on the test thread. Diagnostic allocation failure also fails the test.

The gate selects real buffer, compute, legacy/indexed/depth, dynamic-rendering,
staging-image, dynamic-storage-buffer and occlusion-query workflows. Deliberately
invalid/fake-dispatch tests run separately. Two isolated processes omit a buffer
size and a transfer dependency respectively; the Python control requires the
specific core VUID and SYNC-HAZARD plus nonzero GoogleTest results. This proves
that synchronization validation is active and errors fail without data assertions.

Local Debug invocation from the prepared Nix shell:

```bash
nix develop --command cmake -S . -B build/nix-dev -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug -DVKW_ENABLE_EXAMPLE_BUILD=ON -DVKW_TEST_VALIDATION=ON
nix develop --command cmake --build build/nix-dev --parallel 4
nix develop --command ctest --test-dir build/nix-dev -L validation --output-on-failure --no-tests=error
```

Outside Nix also set VKW_TEST_VALIDATION_LAYER_PATH and VKW_TEST_SWIFTSHADER_ICD
when configuring. The gate is native Linux only; no Windows validation execution
is claimed. No layer/ICD setting is exported to applications or installed runtime
requirements. The sanitizer gate enables the same validation tests. Linux CI runs
the package gate via `nix flake check -L` with existing timeouts/log retention.


## R28-R34 correction verified on 2026-12-16

The results below cover the implementation in the commit containing this record
(parent d606c22db03fba65954452c86ecda859fe923310). New permanent tests were staged
before Git-backed flake verification. Package inputs/tests stayed unchanged after
these final runs; the last edits record the evidence in maintained documentation.
The earlier R14/R18 pixel checks missed the legacy final-transition hazard; the
outgoing dependency and enforced validation gate now close that correction.

| Configuration / command | Result | Local evidence under ignored build/ |
| --- | --- | --- |
| Linux Debug: nix develop --command cmake --build build/refactor-dev --parallel 4; ctest --test-dir build/refactor-dev --output-on-failure --no-tests=error | 71 CTest entries pass, including eight valid validation workflows and the two isolated real core/synchronization controls. | second-build.log, second-tests.log; refactor-dev/Testing/Temporary/LastTest.log |
| Linux Release: nix build .#vkw --out-link build/nix-linux; nix flake check -L --cores 4 --max-jobs 2 | Default 71 and exceptions-off/guard-on 74 entries pass, plus installed consumers, four API option combinations, Xlib/XCB/headless and all three examples. | second-linux-package.log, second-flake.log, second-impure-flake.log |
| Linux sanitizers: nix develop --command python3 scripts/ci/sanitizers.py | Guarded Debug: 74 entries, three examples, instrumented installed consumer and all four precise detection controls pass. | ci/sanitizers/logs/; second-quality.log |
| Quality: format.py --check / --self-test; warning_control.py; regenerate_shaders.py --check; negative_controls.py PREFIX; actionlint | Formatting/LF/CRLF controls, GCC/Clang/native MSVC warning controls, API/CTest failure propagation, reproducible shaders and workflow lint pass. | second-quality.log, second-cross-consumer.log, second-msvc-warnings.log, second-actionlint.log; ci/warnings-* and ci/negative/ |
| ARM64: nix flake check --all-systems --no-build | Evaluation passes; ARM64 binaries were neither built nor executed. | second-evaluation.log |
| Windows cross: VKW_ACCEPT_MSVC_LICENSE=1 nix build --impure .#vkw-windows-msvc; nix flake check --impure -L | Fresh Release MSVC-ABI package, installed link/PE-import and 53-header/API probes pass. Separate installed consumer/examples also freshly compile. | second-windows-build.log, second-impure-flake.log, second-cross-consumer.log |
| Windows execution: native CTest bundle, then consumer.exe and all three standalone examples in PowerShell | 68 GoogleTest cases: 66 pass and the two Linux validation-only controls skip as intended. Installed consumer, compute and depth-occlusion/render output pass using the matching package and bundled Windows SwiftShader. | second-windows-tests.log; second-windows-runtime-tests/Testing/Temporary/LastTest.log; second-windows-consumer.log, second-windows-hello_world.log, second-windows-compute.log, second-windows-offscreen_render.log |
| Native MSVC 19.44.35219: fresh nix/tests configure/build Release and CTest | 53 installed headers plus concrete constructor/API probes compile; multi-TU consumer executes against the freshly cross-built DLL/import library with Boost 1.91 and /MD. | second-native-consumer-configure.log, second-native-consumer-build.log, second-native-consumer-tests.log |
| Installed Linux runtime closure: nix path-info -r build/nix-linux | No SwiftShader or validation-layer dependency. | second-runtime-closure.log |

The two invalid controls skip in ordinary unit runs and are required to fail in
separate Linux validation processes. Windows runtime execution above enables no
validation layer. No Windows sanitizer, display/presentation, host-GPU or ARM64
runtime claim follows from these checks. E03/E05/E06 remain open at the boundaries
in [follow-ups](follow-ups.md). Hosted CI remains a separate post-push execution.
