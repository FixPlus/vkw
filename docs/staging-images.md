# Linear staging images

StagingImage owns a host-visible, persistently mapped 2D linear image with one
single-plane color subresource, one sample and transfer source/destination usage.
It starts in PREINITIALIZED layout, so host writes can be preserved by an
explicit transition. It uses VMA AUTO_PREFER_HOST with RANDOM host access,
MAPPED and required HOST_VISIBLE memory; coherent/cached memory is preferred,
not required. The allocator and device must outlive the image and GPU work.

Construction queries the exact format/type/tiling/usage combination and limits.
Unsupported combinations, excessive extents, multi-plane formats and unusable
mapped layouts report StagingImageUnsupported (fatal with wrapper exceptions
disabled). Normal Vulkan allocation failures retain VulkanError diagnostics.
There is no promise that an arbitrary color format supports linear transfers.
The generated registry classification rejects multi-plane formats because this
interface exposes one color subresource, not separately mapped planes.

mapped() borrows allocation bytes and includes padding. Locate a row at
mapped().data() + subresourceLayout().offset + y * subresourceLayout().rowPitch;
use the format's texel/block layout to locate data within that row. Neither row
pitch nor allocation size is a logical pixel count. The span expires when the
allocation is destroyed/transferred or explicitly unmapped; keep the persistent
mapping active during host access. Public AllocatedImage access permits normal
transfer commands and allocation inspection.

After host writes, call flush() and record a HOST_WRITE to TRANSFER_READ barrier
and PREINITIALIZED to TRANSFER_SRC_OPTIMAL transition before copying. Before host
reads, transition from transfer writes to GENERAL with TRANSFER_WRITE to
HOST_READ synchronization, wait for the submission fence, then invalidate().
These helpers cover the allocation; VMA handles noncoherent alignment. Coherence
does not remove execution or layout synchronization requirements.

StagingImageTest uploads a nonuniform 7 by 5 RGBA8 pattern through an optimal
image to a second linear image, compares every channel using both actual row
pitches, and checks mapping/layout bounds. Linux and Windows SwiftShader run the
same test. A controlled format query verifies rejection before allocation;
unsupported multi-plane formats are also rejected. Additional formats, planes,
arrays, depth/stencil and mip workflows require E08 capability-specific tests.
