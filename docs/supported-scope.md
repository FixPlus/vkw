# Supported scope and evidence

The supported workflows are the bounded operations below. Header/source presence
alone is not runtime verification. Everything listed as unverified is outside
the supported workflow claim until its named follow-up is completed. See
[contracts](contracts.md), [platform backends](surface-backends.md) and
[verification commands](verification.md).

| Area | Implemented/verified scope | Evidence and limitations |
| --- | --- | --- |
| Loading/dispatch | Runtime loading, instance/device setup and required-entry validation | LibraryTest, DeviceTest, fake-loader missing-entry/version/extension tests; Linux and Windows loader/runtime execution. |
| Allocation | VMA-backed buffers/images, mapped access, cache forwarding, aligned host allocator | BufferTransferTest, FakeDispatchTest mapping retry, allocator failure injection and the guarded ASan/UBSan/LSan gate. MemoryStatisticsTest verifies owned VMA totals/per-heap/type counts and before/during/after allocation invariants; budget estimates are not a free-memory guarantee. |
| Buffers | Typed/staging upload, device copy and synchronized readback | Exact patterns of 1/65/257 uint32_t elements; metadata/usage/move regressions; controlled noncoherent seam. Hardware noncoherent memory has not been exercised. |
| Images/views | Owned 2D RGBA8 color and D32 depth, views, transitions and image-to-buffer readback | RenderTest and DynamicRenderTest assert interior/background pixels and depth occlusion. ImageMetadataTest/ImageTest verify owned queue-family snapshots, allocation/view moves and guarded view lifetimes; metadata aspect tests do not imply rendered-stencil coverage. Other dimensions, arrays/cubes, stencil/packed depth-stencil, mip workflows and arbitrary format combinations remain E08. StagingImageTest additionally round-trips a 7 by 5 RGBA8 pattern through linear/optimal images with actual row pitches and mapping synchronization; unsupported staging formats fail before allocation. See [staging-image contracts](staging-images.md). |
| Descriptors | Storage-buffer layout, pool, write and single-set compute binding | ComputeTest validates observable shader results. DynamicDescriptorTest captures single/multiple-set offsets in ascending binding/array-element order and executes aligned dynamic storage-buffer windows through both bind helpers. Sampled images/samplers and shader execution of dynamic descriptor arrays remain E06. Resource contents are borrowed handles. |
| Queues/recording | Primary buffer transfer/compute/graphics, queue submission and fence completion | BufferTransferTest, ComputeTest, RenderTest; exact command-argument capture. Batch submit is instantiated. Queues require external synchronization. |
| Secondary buffers | Inherited legacy render-pass recording/execution, exactly one subpass | CommandTest captures the secondary level and executes a valid secondary buffer with fence completion. General secondary compute/transfer/dynamic workflows remain E02. |
| Compute pipelines | Single compute entry point, storage-buffer dispatch and specialization | Exact default and two specialized result arrays; temporary/copy/move constants; reproducible embedded SPIR-V 1.0 fixtures. |
| Graphics pipelines | Vertex/fragment triangle list, one color attachment, D32 depth, one viewport/scissor | Default draw and drawIndexed render pixels. Stage constraints, rejected viewport/scissor counts, multiview flags and owned sample-mask forwarding have compiler/metadata/error tests. Other stages, viewports, rendered multisampling/state combinations and expanded graphics workflows remain E01. |
| Render passes/framebuffers | Owned attachment references, color/depth pass and framebuffer lifetimes | Repeated/copy/move create-info regressions plus real depth-tested rendering. Multi-subpass description/raw handles remain available; wrapper pipeline/recording requests reject multiple subpasses before recording (E02). |
| Dynamic rendering | Vulkan 1.3 with dynamicRendering explicitly enabled; single-view color/depth | DynamicRenderTest renders and reads the same scene. Multiview and dynamic secondary workflows are outside this scope. |
| Synchronization | Fence completion and transfer/host/shader/image barriers used by workflows | Real shader/copy completion and readback; Linux core/synchronization validation gate includes legacy final transitions, with core and synchronization negative controls. Semaphore/timeline/event combinations and advanced synchronization remain unverified; use Vulkan rules for raw operations. |
| Queries/pipeline caches | Scalar non-precise occlusion results in 32/64 bits after completion; query VkResult error policy | QueryTest verifies empty and rasterized sample counts under validation; FakeDispatchTest captures count/capacity/stride/flags and injects device loss/NOT_READY, including exceptions-off subprocesses. Other query shapes/availability and cache serialization/reuse remain E05. |
| SPIR-V linking/reflection | Context lifecycle; shader entry-point/stage reflection during creation | Installed smoke consumer and real compute/graphics shader construction. Linked-module results and extended reflection products remain E04. |
| Surfaces/swapchains/presentation | Win32/Xlib/XCB constructor compilation; presentation overload instantiation and controlled builder storage/borrow tests; explicit backend dependencies | Xlib-only, XCB-only, both and headless installed probes. Real window creation, acquisition/recreation and presentation remain unverified (E03). Headless rendering supplies no display/presentation claim. |
| Typed feature selection | Core features plus Vulkan11 (API 1.2) and Vulkan13 (API 1.3) aggregate records | Generator filtering, real query/enable chains and deterministic unavailable/older-device capability tests enforce version constraints. Vulkan 1.2/1.4 typed feature expansion is E07; this is not complete feature coverage. |

## Platform evidence

| Configuration | Evidence | Claim boundary |
| --- | --- | --- |
| x86-64 Linux, pinned Nix toolchain | Default and exceptions-off/reference-guard-on runtime/unit/installed consumers; all four API option combinations | SwiftShader CPU execution without a display or physical GPU. Host GPU/drivers and other distributions need separate integration checks. |
| Native Linux sanitizers | Instrumented runtime (including VMA/prepared SPIRV-Reflect), guarded unit/workflows, three examples and installed consumer; four detection controls | Pinned GCC; prebuilt SwiftShader/LLVM/SPIRV-Tools/loader are uninstrumented. No Windows sanitizer claim; see sanitizers.md. |
| ARM64 Linux | All-system flake evaluation | Evaluated only; no ARM64 binaries have been built or executed here. |
| Windows x64 Release, Clang MSVC ABI | Cross-build, PE import/installed link checks, then native Windows SwiftShader bundle execution | /MD with matching target dependencies. Compilation/linking and execution are recorded separately. |
| Native MSVC 19.44 consumer | Installed multi-TU consumer and public API probes compiled/ran against the cross-built DLL/import library | Consumer interoperability; this does not establish a native build of every runtime configuration. |
| Windows Debug/ARM64, macOS, Wayland | Unsupported configurations | No corresponding verified runtime/toolchain/backend is exposed. |

Public .hpp/.h checks discover the inventory and instantiate representative
buffer/image/descriptor/pipeline/queue/range APIs, using build-tree and installed
targets. Their logs print the inventory. Generated .inc fragments depend on
owning-header macros/namespaces and are not standalone headers. Runtime.h has a
C ABI but is compiled as a C++ header; it is not a C-source-compatibility claim.
Wrapper exceptions-off does not imply compiler -fno-exceptions support.

The original review did not measure line coverage. This work reports behavioral,
compiler and platform evidence; it does not report a numerical coverage rate.
[Graphics and feature contracts](graphics-and-features.md) describe enforced stage,
subpass, viewport, dynamic rendering and typed-record limits.
Remaining bounded expansions are listed in [follow-ups](follow-ups.md).
