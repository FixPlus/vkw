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
