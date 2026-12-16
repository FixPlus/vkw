# Graphics, recording and typed feature limits

The supported shader wrappers are VertexShader, FragmentShader and ComputeShader.
Shader<Stage> constrains those three stages; graphics builders accept only vertex
and fragment shaders, and compute builders require ComputeShader. ShaderBase
also rejects unsupported stage identifiers and verifies the module's single entry
point/stage before creating a Vulkan shader module. Geometry, tessellation, mesh,
ray-tracing and additional entry-point workflows require E01.

Legacy graphics builders and primary/inherited-secondary RenderPassRecorder
require exactly one subpass. RenderPassCreateInfo can still describe several
subpasses for raw Vulkan use; wrapper pipeline/recorder construction rejects such
a pass before starting recording or substituting subpass zero. The pipeline's
color blend count uses that subpass's color attachment slots, not the total number
of color images in the pass. CommandTest verifies valid inherited secondary
execution; multi-subpass selection and broader secondary workflows require E02.

GraphicsPipelineCreateInfo fixes the viewport and scissor counts at one. Recorder
setViewports/setScissors accept exactly one element at index zero and reject other
requests with LogicError in Release and Debug. Set the corresponding dynamic
states and values as the rendering workflows demonstrate. Sample masks retain the
requested words and conversions refresh their pointers after copies/moves. Their
word count must match the sample count, including after changing multisampling.
Multisample metadata checks do not claim a rendered multisample workflow (E01/E08).
Device feature/format support and other Vulkan state validity remain caller
preconditions beyond the documented checks.

Dynamic rendering requires device API 1.3 and explicitly enabled dynamicRendering
at actual pipeline creation and pass recording. Builder-only metadata inspection
remains possible before that check. The supported recorder uses inline commands,
zero rendering flags, one layer and no multiview. Nonzero flags are rejected by
RenderingInfo::setFlags. The old boolean on addColorAttachment is retained for
source compatibility, but true now reports LogicError: it previously interpreted
an attachment index as a view bit. Pass false for ordinary attachments; the value
never disables an attachment. Actual multiview needs view/layer configuration and
capability-specific tests (E01/E02/E08).

## Typed feature records

| Selection | Registry record | Required application/device API |
| --- | --- | --- |
| feature | VkPhysicalDeviceFeatures | 1.0 |
| feature_v11 | VkPhysicalDeviceVulkan11Features | 1.2 |
| feature_v13 | VkPhysicalDeviceVulkan13Features | 1.3 |

The Vulkan11 aggregate describes promoted 1.1 features but was introduced in
Vulkan 1.2. This bounded API does not provide the separate 1.1 extension/core
feature structs. It queries aggregate records only when both the application's
instance version and the physical device support their required version. The
1.2 chain contains the 1.1 aggregate; the 1.3 chain additionally contains the 1.3
aggregate. It never silently adds a 1.2 or 1.4 typed record. See the
[Vulkan11 aggregate specification](https://docs.vulkan.org/refpages/latest/refpages/source/VkPhysicalDeviceVulkan11Features.html).

Request the device version before enabling typed features. A lower requested
version reports LogicError before enabling an aggregate feature. A supported
version with an unavailable capability reports FeatureUnsupported<Enum> with its
name. Once enabled, the requested version cannot drop below that feature record's
required version. A device request cannot exceed the physical device or the
application's declared instance API version; see
[VkApplicationInfo](https://docs.vulkan.org/refpages/latest/refpages/source/VkApplicationInfo.html).
Generated enum members select only VkBool32 members for the Vulkan API in those
exact records, preserving registry order. Synthetic registry tests cover filtering
and missing records; real query/enable tests and controlled unavailable/older-device
queries cover chain versions, names and copy ownership.

## Raw Vulkan access and expansion

Wrappers expose their Vk handles and loaded core/extension dispatch. For example,
static_cast<VkCommandBuffer>(commands) and device.core<1,0>() allow a caller to
record valid Vulkan operations beyond recorder helpers. Raw structs and dispatch
can also describe additional feature records or multi-subpass pipelines/passes.
The caller must query and enable capabilities, own pNext/array storage, synchronize
operations and ensure GPU/resource lifetimes. Do not mix wrapper pass scopes with
raw begin/end/next-subpass calls that invalidate their scope assumptions.

E01 owns broader stages/state and multiview, E02 owns subpass/secondary workflows,
E07 owns additional typed feature records, and E08 owns additional image/sample
capabilities. [Follow-up acceptance criteria](follow-ups.md) require positive
shader/pixel or query/enable evidence before expanding the supported scope.
