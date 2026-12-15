# Incremental code quality gates

Formatting uses clang-format 21.1.8 from the pinned Nixpkgs input in flake.nix.
The existing .clang-format remains LLVM-based. In the prepared WSL shell:

```bash
nix develop --command python3 scripts/ci/format.py --check
nix develop --command python3 scripts/ci/format.py --apply
nix develop --command python3 scripts/ci/format.py --check --changed HEAD~1
nix develop --command python3 scripts/ci/format.py --self-test
```

[The baseline](../scripts/ci/format-baseline.txt) names the intentionally formatted
pipeline/image components and selected owned files involved in this refactor.
CI checks the complete baseline; --changed intersects it with a Git diff for
local use. Files outside that list are not yet formatting-gated. Expand the list
only after formatting those owned files in an isolated formatting commit.
Generated headers/fixtures, vendored code and build outputs are excluded.

The helper preserves each file's LF/CRLF convention, including during --apply;
it does not add line-ending attributes or normalize the repository. Negative
controls under ignored build/ prove that a deliberate violation fails and that
check/apply agree for both LF and CRLF. A matching native formatter may be used;
the helper rejects a different version to keep local and CI results identical.

## Compiler warnings

VKW_ENABLE_WARNINGS defaults to ON for owned build targets and the API checker.
Warnings.cmake applies options privately; installed vkw::vkwrt usage requirements
do not carry warnings-as-errors. Runtime.cpp, tests, examples and the installed
smoke consumer are gated. VmaImplementation.cpp and vendored SPIRV-Reflect C
implementation keep upstream/compiler defaults. Generated declaration fragments
are exercised through their owning public headers, not compiled as standalone
implementation targets.

GCC gates return-type, definite uninitialized use, parentheses, logical-not-parentheses,
reorder, unused-result, int-in-bool-context and missing-requires. Clang gates the shared supported set plus bool-conversion.
MSVC enables C4715/C4700/C4800 as errors; clang-cl also receives the Clang set via
/clang:. This is a selected baseline, not a claim that all compiler warnings or
all narrowing conversions are clean. Broad -Wconversion/-Wall-as-error adoption
remains future incremental work; SDK/VMA nullability warnings are not promoted.

```bash
nix develop --command python3 scripts/ci/warning_control.py
```

The negative control compiles a deliberately missing return through the same
private helper and requires a diagnostic and nonzero build exit. --toolchain
accepts the cross-toolchain file for a separate Windows check and never executes
its target binary. Private opt-out is available with -DVKW_ENABLE_WARNINGS=OFF;
the CI verification and negative control use the enabled policy.

GCC's informational virtual-move-assign diagnostic on image metadata intermediates
is not promoted: ImageInterface intentionally shares immutable snapshots so
repeated virtual-base metadata moves are idempotent, with explicit regression
coverage. Concrete image-view assignment transfers its diagnostic reference and
handle exactly once; a moved-view lifetime regression protects that distinction.

Native MSVC can exercise the same control from PowerShell without a developer
shell by selecting its Visual Studio generator:

```powershell
python scripts/ci/warning_control.py --generator "Visual Studio 17 2022"
```

Custom vertex binding descriptions must provide uint32_t binding and a
VkVertexInputBindingDescription value (const/constexpr qualifiers are accepted).
The concept now checks type satisfaction rather than merely whether a concept
expression can be formed; malformed descriptions are rejected by API probes.
The warning audit also corrected declaration-order initializer lists, including
the dispatch generator, without editing generated outputs by hand.

Potential-uninitialized GCC diagnostics remain visible warnings. In the pinned
GCC 16 guarded/ASan build, its heuristic reports shared_ptr fields while
inlining ImageRestInterface's abstract virtual-base constructor; ImageInterface
has already default-constructed those fields. This single diagnostic category
is not promoted, while definite uninitialized use remains an error. Runtime
sanitizer instrumentation and diagnostics are unchanged; no sanitizer report is
suppressed by the warning policy.
