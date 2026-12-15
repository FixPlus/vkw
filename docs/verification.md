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
