# Bounded expansion follow-ups

These are outside the current supported workflow scope. They require separate
feature work after R01-R27 stabilization; their presence does not imply existing
runtime verification. Unsupported OS/backend configurations remain unsupported.

| ID | Priority | Scope | Owner | Status | Acceptance criteria |
| --- | --- | --- | --- | --- | --- |
| E01 | P3 | Broader shader/graphics state and multiview | Unassigned | todo | Add explicitly selected stages/state capabilities, positive shader/pixel tests and rejected unsupported combinations; retain the vertex/fragment/compute baseline. |
| E02 | P3 | Multi-subpass and broader secondary recording | Unassigned | todo | Select subpass/inheritance explicitly and verify recorded output/synchronization for each new path; no implicit subpass-zero substitution. |
| E03 | P2 | Presentation integration | Unassigned | todo | Compile all surface/swapchain/presentation builder operations and run window creation, acquire/present/recreate and lifetime/failure tests on Win32 and selected Linux backends with actual displays. |
| E04 | P2 | SPIR-V link/reflection products | Unassigned | todo | Link reproducible modules, validate and execute the result, and assert reflected descriptor/layout/entry-point products and failures. |
| E05 | P2 | Query and pipeline-cache workflows | Unassigned | todo | Verify query results/availability and cache serialization/reuse/error handling on supported driver capabilities with portable fixtures. |
| E06 | P2 | Image/sampler and dynamic-offset descriptors | Unassigned | todo | Assert captured offsets/bindings and real sampled-image results, including array/layout/lifetime and invalid-input cases. |
| E07 | P3 | Additional typed feature versions | Unassigned | todo | Extend registry generation/query/enable chains for explicitly named versions, with synthetic generator and real supported/unavailable capability tests. |
| E08 | P2 | Broader image formats/types | Unassigned | todo | Add capability-specific array/cube/mip/stencil/multisample workflows with correct aspects, layouts, row pitches and readback; document unsupported combinations. |

New OS/architecture/backend work (including Wayland, macOS, Windows ARM64 and
Windows Debug) needs its own toolchain, dependency, loader and runtime gates.
It is not bundled into these bounded reliability changes.


R28-R33 provide bounded evidence within E03/E05/E06: presentation builder
instantiation/storage tests, scalar occlusion results/error reporting and dynamic
buffer offset capture/scalar shader selection. E03 remains open for displays and
acquire/present/recreate. E05 retains other query shapes/availability and pipeline
caches. E06 retains image/sampler descriptors, dynamic-array shader execution and
broader multi-set/update/lifetime workflows.

Second-audit directions A01-A07 remain future planning inputs: extend validation
with new capabilities; audit concrete overloads/configuration equality and
allocation-failure validity; simplify ownership incrementally; prioritize broader
descriptor/WSI reliability; close cache/SPIR-V products; expand actual platform
execution; grow formatting and measured coverage in bounded changes. They are
not completed by R28-R34. PipelineLayoutInfo equality still compares layouts/flags
without push-constant ranges; this pre-existing related issue is recorded for the
operation/equality audit rather than expanded into the constructor repair.
