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

## Local closure on 2026-12-16

The completed refactor was checked locally with the pinned dependencies:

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
