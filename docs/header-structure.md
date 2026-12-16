# Public header responsibilities

Existing applications can continue including Pipeline.hpp. Focused headers expose
the same declarations and are installed and independently compiled by the API
inventory. Dependencies flow toward Vulkan/device/resource primitives; none of
the focused pipeline headers includes the umbrella.

| Header | Responsibility and Vulkan-view ownership |
| --- | --- |
| SpecializationConstants.hpp | Owns entry and byte arrays; get/conversion views borrow them until mutation, assignment, move or destruction. |
| PipelineLayout.hpp | Owns push constants and raw layout-handle arrays; StrongReference borrows descriptor layout objects. |
| VertexInputState.hpp | Descriptions are immutable static arrays per template instantiation; base views borrow those arrays. Custom base implementations supply their own storage lifetime. |
| PipelineState.hpp | Fixed state values and owned dynamic-rendering attachment formats; format pointers are refreshed by copy/move operations. |
| GraphicsPipelineCreateInfo.hpp | Owns shader-stage cache, specialization bytes and state arrays. Layout, shader, vertex-input and render-pass objects are borrowed and must outlive creation/use as described in contracts. Conversion refreshes views into current storage. |
| ComputePipelineCreateInfo.hpp | Owns specialization storage and borrows layout/shader objects. |
| PipelineHandle.hpp | Owns VkPipeline destruction; borrows device. Builders are consumed synchronously, not retained by pipeline objects. |

See [contracts](contracts.md) for synchronization and view invalidation rules.
The extraction preserves names, defaults, handle access and the shared runtime ABI.

## Image components

Image.hpp also remains a compatibility umbrella. The dependency direction is
metadata -> type/configuration or allocation -> concrete owned/borrowed image
and view interfaces; focused headers never include the umbrella.

| Header | Responsibility |
| --- | --- |
| ImageMetadata.hpp | Scalar metadata, format channel helpers and complete aspect ranges. Owns immutable queue-family snapshots shared across metadata copies/moves. |
| ImageTypes.hpp | Dimension, pixel/aspect and array constraints; validated common image configuration and typed interfaces. |
| ImageAllocation.hpp | AllocatedImage owns the allocation; NonOwingImage/NonOwningImage borrows a raw handle. |
| ImageView.hpp | Typed view configuration, VkImageView ownership and diagnostic image/device references. |
| ImageOwned.hpp | Concrete typed Image composition with allocation ownership. |
| SwapChainImage.hpp | Swapchain-owned handles with typed metadata; only SwapChain constructs these wrappers. |
| StagingImage.hpp | Host-visible linear staging allocation, capability checks and mapped subresource layout. |
