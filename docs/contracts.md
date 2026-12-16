# Ownership and operation contracts

These contracts apply to the C++ wrappers and their borrowed Vulkan views. The
shared runtime keeps its C ABI; the wrappers require C++20. Link the exported
vkw::vkwrt target so every translation unit uses matching exception, guard and
platform options. Disabling wrapper exceptions is not compiler -fno-exceptions
support. [Verification](verification.md) and [workflow fixtures](../test/workflows)
name executable evidence rather than implying complete API coverage.

## Parents, children and GPU completion

A StrongReference diagnoses a lifetime; it does not own, retain, or destroy its
target. ReferenceGuard atomics do not make resources thread safe. Finish pending
GPU work before destroying or reusing its resources, even when no guard error
occurs. A successful queue submission is not completion; wait on a fence or an
appropriate idle/synchronization operation.

| Parent/owner | Dependent/borrower | Required lifetime |
| --- | --- | --- |
| Library | Instance and loaded dispatch | Library outlives instances and their operations. |
| Instance | Device, physical handles, surfaces, validation | Keep the instance alive through operations on these objects; destroy dependent wrappers first. |
| Device | Allocator and device resources | Device outlives allocations, handles, views, pools, queues and pipelines. |
| DeviceAllocator / its VMA allocator | Buffer and allocated image storage | Allocator outlives every allocation it created. Allocation owns its implementation, which borrows the allocator. |
| CommandPool | Primary/secondary buffer wrappers and their command storage | Pool owns Vulkan buffer storage. Destroy wrappers and complete submissions before pool destruction/reset. |
| Command buffer | BufferRecorder and pass recorders | Keep the buffer alive, unmoved and recording throughout nested recorder scopes. End pass scopes before the outer recording scope. |
| Image / swapchain | Image views / borrowed swapchain images | Image outlives views and every GPU use. Swapchain images are borrowed and are invalidated by swapchain recreation/destruction. |
| Image views and RenderPass | FrameBuffer | FrameBuffer retains diagnostic references to its views and render pass; destroy it first. |
| Layouts, shaders, vertex input | Pipeline create-info builders | Builders borrow these objects; they own specialization bytes. Dependencies outlive builders/conversions. |
| Device | Pipeline handle | Pipeline owns its handle and borrows the device. It does not own its builder, shader modules or pipeline layout. Keep layouts alive for commands that explicitly use them. |
| DescriptorPool | DescriptorSet | Pool outlives sets and GPU use. Without FREE_DESCRIPTOR_SET, set storage is reclaimed by the pool, not individual wrapper destruction. |
| Buffers/images/views/samplers | Descriptor contents, SubmitInfo, command streams | These contain raw handles, not ownership. Resources outlive all pending GPU use. Submission arrays themselves need only survive the submit call. |
| Validation / SPIRVLinkContext | Callback target/user data | Callable targets and user data remain valid while callbacks can occur. Copy borrowed message strings if retaining them. |

For example, declare allocator, buffers, pool, command buffers, queue and fence
in dependency order, then wait before leaving the scope. The reverse destruction
order in [BufferTransfer.hpp](../test/workflows/BufferTransfer.hpp),
[Compute.hpp](../test/workflows/Compute.hpp) and
[Render.hpp](../test/workflows/Render.hpp) demonstrates this pattern.

Moving a live guarded target while another wrapper refers to it is an error.
Unique handle/allocation owners transfer ownership on supported moves; destroy
or reassign moved-from owners without using their handles, parent accessors,
mapping methods or cached views. Rebuild borrowed create-info views from the
destination after any copy/move/assignment. A moved-from StrongReference is
inactive; destruction and reassignment are supported, and copying/moving it
preserves inactivity. Do not dereference it until rebound. Self-assignment is a
no-op. Guard-disabled builds retain these lifetime preconditions.

## Borrowed data and views

| API/data | Owner and invalidation |
| --- | --- |
| Allocation::mapped<T>(), Buffer::mapped() | Allocation owns storage; the span borrows a mapping. Unmap, allocation destruction or transfer of the owner invalidates the caller's view. Empty means unmapped. Use trivially copyable binary payloads; do not construct nontrivial C++ objects in GPU storage. |
| allocationSize / bufferSize / typed size | Allocation size is storage bytes and may include padding. Buffer size is logical bytes; typed size is element count. Restrict buffer accesses to its logical elements even if a mapped allocation span is larger. |
| RenderPassCreateInfo::get() | Returned pointers refer to owned attachments/subpasses and a mutable cache. Another get(), mutation, assignment, move or destruction invalidates prior views. Copies/moves must rebuild with get(). |
| SpecializationConstants and compute/graphics conversions | Constants own map entries and bytes. Vulkan descriptors borrow them. Rebuild after copy/move/assignment; mutation can reallocate. Graphics conversion also refreshes stage/state caches. Serialize conversions on the same builder. |
| PipelineLayoutInfo::info(), descriptor writes/pool info | Pointer fields borrow their owning builder arrays. Use immediately for creation/update; do not retain across owner mutation/movement/destruction. Descriptor writes own their arrays but not the referenced Vulkan resources. |
| VkBufferCreateInfo inputs / BufferBase metadata | Pointer-bearing creation inputs are consumed synchronously. Buffer retains scalar metadata, not pNext or queue-family pointers. |
| SharingInfo and image fullInfo() | SharingInfo owns its indices; image configuration snapshots them into immutable owned storage shared by metadata copies/moves. fullInfo() borrows this snapshot for the owner/view lifetime. |
| SPIRVModule::code(), shader input | Module owns code bytes. Shader creation/reflection consumes them synchronously; Shader does not retain the input module. A code span still borrows its module. |
| Instance application/engine names | Use null-terminated strings valid through instance construction. A string_view alone does not guarantee null termination. |
| Validation Message / SPIR-V message text | Name/text/source views borrow callback payloads for the callback duration only. Copy strings to retain them. |

Compatibility correction: GraphicsPipelineCreateInfo::shader<Stage>().second is
now owning SpecializationConstants. Call .get() (or convert to
VkSpecializationInfo) to obtain the Vulkan view. Public umbrella include paths
and C runtime function signatures remain available.

## Mapping and synchronization

Map only host-visible allocations. mappable() tests HOST_VISIBLE; coherent()
tests HOST_COHERENT. Coherence does not replace execution synchronization.
Flush host writes before device reads and invalidate device writes after a fence
or equivalent completion before host reads. Byte offsets/sizes are relative to
the allocation; VMA handles required noncoherent atom alignment. Calling flush or
invalidate on coherent memory is valid and may be a no-op inside VMA.

A successful explicit default-allocation map acquires one mapping obligation;
repeated map() does not acquire another. unmap() releases that obligation.
Creation-time persistent mappings remain owned by VMA until allocation teardown.
A failed map acquires no obligation and can be retried. The controlled
noncoherent regression checks forwarding/lifetimes; SwiftShader does not imply
coverage of a physical noncoherent memory type.

## Threading

- Serialize operations on the same queue (including separate Queue wrappers for
  one VkQueue), pools, command buffers and mutable descriptor state as Vulkan
  requires. Recording one buffer from several threads is unsupported.
- Serialize builder mutation and conversion, even const conversions that rebuild
  internal caches. Keep nested recorder scopes on the recording thread.
- VMA's default internal synchronization is not a general wrapper guarantee.
  Serialize allocator replacement, onFrame/statistics coordination and custom
  allocator state. Custom DeviceAllocationBase implementations define their own
  synchronization obligations.
- Synchronize CPU access to mapped data and its host/GPU ownership separately.
  Guard atomics provide neither data-race protection nor GPU memory barriers.
- Configure HostAllocator and irrecoverable callbacks before concurrent resource
  work. The global callback vector and allocator keeper have no configuration
  lock. Replace an allocator only when no live allocations/objects use the old
  callbacks; Vulkan allocation/free callbacks must match.
- Validation callbacks can run on driver threads. Callback targets must be thread
  safe, must not throw across the Vulkan C callback boundary, and must respect
  Vulkan's callback/reentrancy restrictions. Irrecoverable callbacks must not
  throw or recursively change global wrapper state.

## Errors and fatal paths

With VKW_ENABLE_EXCEPTIONS, reported wrapper errors throw their documented Error
subtype: VulkanLoadError for global loading, VulkanSymbolMissing for a missing
required dispatch entry, VulkanError for a failing VkResult, and the respective
extension/feature/version/logic error for rejected requests. Standard C++
allocation/container exceptions remain distinct. Without wrapper exceptions,
postError invokes irrecoverable callbacks and terminates. Fatal policies do not
unwind C++ stack frames; subprocess tests verify callbacks/diagnostics rather
than claiming recoverable cleanup after process termination.

Allocating constructors and mutators use noexcept(ExceptionsDisabled), or leave
noexcept unspecified when ordinary value/container exceptions are supported.
Error constructors can allocate and are not noexcept. Standard allocation failure
propagates in recoverable contexts with exceptions enabled; an allocation failure
inside a noexcept/fatal context terminates. Wrapper exceptions-off does not mean
compiler-level -fno-exceptions.

Public argument checks use LogicError in Release as well as Debug: buffer counts
must be nonzero and fit VkDeviceSize, buffer/mapped payloads must be trivially
copyable, image dimensions/layers/mips and depth/color aspects must agree, and
builder capacities/binding/blend indices must exist. Render-pass dependency
pointers must identify subpasses owned by that builder (null means external).
Unknown format channel sizes report zero. [Graphics and feature limits](graphics-and-features.md)
reject unsupported stages, multi-subpass wrapper recording, viewport/scissor
counts and multiview flags; typed aggregate features require their API versions.
Raw Vulkan validity remains the
caller's responsibility beyond these bounded wrapper checks.

Specialization constants own their byte representation. C++ bool is encoded as
VkBool32; other payloads must be trivially copyable. DescriptorPoolInfo::info()
and DeviceInfo::info() refresh pointers into their current owner after copies,
moves and assignment; returned views are invalidated by mutation/destruction.
CompiledInstanceCreateInfo intentionally permits neither copying nor moving.
Private generator macros do not replace application STRINGIFY definitions.

Recorder destruction treats failed vkEndCommandBuffer as irrecoverable in both
exception modes. Validation callbacks turn optional null message strings into
empty views and contain user exceptions at the C boundary with an irrecoverable
error. Tests exercise these fatal policies in subprocesses.

Destruction, guard violations and errors that cannot be recovered locally use a
fatal policy in either option configuration. Callbacks receive the Error for
logging; they must not throw. Tests isolate fatal paths, and recoverable failure
tests assert exact partial-construction cleanup and retry behavior.

The host C allocator family has these rules: use a nonzero power-of-two
alignment; requested size need not be an alignment multiple. Failed nonzero
reallocation leaves the original allocation valid. Reallocation to zero frees
and returns null; allocation of zero returns null; free accepts null. Use only
matching vkw_hostMalloc/Realloc/Free pointers, not arbitrary malloc/CRT pointers.
Linux rejects invalid alignment and checked arithmetic overflow with null;
Windows uses the CRT's alignment preconditions. Allocation callbacks are noexcept
and must report failure without throwing.

Raw Vulkan structs and entry points remain an escape hatch; callers still obey
Vulkan validity, feature and external-synchronization requirements. The wrappers
are not a replacement for validation-layer or presentation/hardware testing.

## Image components

Image.hpp remains the compatibility umbrella. [Header responsibilities](header-structure.md)
map metadata, configuration, allocation ownership and views to focused headers.
ImageInterface metadata owns an immutable snapshot of concurrent queue-family
indices. Metadata copies and moves share this snapshot, so fullInfo() pointers
remain valid while the corresponding metadata owner lives; changing/destroying
an owner invalidates its returned view contract. This sharing owns only host
metadata and does not share or extend Vulkan image/allocation lifetime.

Allocated Image objects remain move-only. Move or reassign an image only when
no view/child refers to it and GPU use is complete. A view now retains a diagnostic
StrongReference to ImageInterface and separately borrows its device. It owns the
VkImageView, not its VkImage. Move views only without dependent framebuffers or
other retained references. Guard-enabled builds diagnose a view outliving its
image. Guard-disabled builds retain these same lifetime preconditions.

SwapChainImage and NonOwingImage borrow handles; NonOwningImage is a compatible
spelling alias for the existing NonOwingImage class. Borrowed objects never free
images. Recreating/destroying a swapchain invalidates its borrowed images/views;
no swapchain ownership is transferred. Complete subresource ranges preserve
color, depth and stencil aspect metadata; this does not add a rendered-stencil
workflow claim. [Staging images](staging-images.md) expose persistent host-visible
mapping and the actual single-plane linear subresource layout. Respect its
offset/rowPitch and explicit flush, invalidate, layout and completion rules.

Detailed allocator statistics are owned snapshots, including per-heap/type
counts and budget estimates. Serialize queries with allocator mutations; driver
budget usage is not a free-memory guarantee. See
[allocation statistics](allocation-statistics.md) for field meanings and the
legacy available field's compatibility behavior.


## Corrected configuration and result paths (R28-R33)

`PipelineLayout(device, PipelineLayoutInfo)` consumes the complete configuration,
including descriptor layouts, push-constant ranges and flags. Earlier versions
accepted this range-like object but discarded its ranges and flags. Existing
single-layout and layout-range constructors remain available. The info owns its
handle/range arrays and rebuilds views on demand after copies and moves; referenced
descriptor layout wrappers must still outlive it.

Dynamic buffer offsets are passed in set order, ascending binding, then ascending
array element. `setDynamicOffset(binding, offset)` selects element zero;
`setDynamicOffset(binding, offset, arrayElement)` selects another element. Every
dynamic descriptor array element starts with offset zero. Invalid/non-dynamic
bindings and out-of-range elements report LogicError in Debug and Release.
Offsets must meet the device's uniform/storage buffer alignment and range limits.
The current runtime shader regression exercises scalar dynamic storage windows;
array and multi-set offset ordering have exact dispatch-capture coverage.

QueryPool's uint32/uint64 result overloads retrieve one scalar per query, starting
at zero, with WAIT and optionally 64_BIT. The count is bounded by both pool and
span capacity; an empty output performs no Vulkan call. Every result other than
VK_SUCCESS, including unexpected VK_NOT_READY with WAIT, reports VulkanError
(or the configured fatal policy without exceptions). The checked runtime query
type is non-precise occlusion: empty and rasterized sample counts after fence
completion. Multi-value pipeline statistics, availability fields and arbitrary
query result shapes are outside this contract.

PresentInfo owns swapchain-handle/image-index/semaphore arrays and borrows its
swapchains, including their extension dispatch. Copies and moves preserve those
borrows and destination views; updateImages reads the borrowed chains' current
acquired indices. Empty swapchain ranges and chains with no acquired image report
LogicError. Wait-semaphore ranges may be empty. Acquiring, presenting, recreating
and tracking presentation completion still require a separately verified WSI
workflow; these builder tests establish no display integration.

The shared legacy offscreen workflow uses an explicit outgoing subpass dependency
from color attachment output/write to transfer/read. This also synchronizes the
automatic final layout transition. The previous R14/R18 pixel-only evidence missed
that hazard. Linux core/synchronization validation now checks these valid workflows
and fails on errors independently of their pixels; ordinary applications keep
their own layer and driver configuration.
