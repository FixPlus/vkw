# Wrapper workflow evidence

BufferTransfer.hpp uses VMA allocation, typed/staging buffers, transfer recorder,
queue submission and fence wrappers. It flushes uploads, records transfer/host
barriers, waits, invalidates readback and returns every requested element. Raw
Vulkan is limited to the argument structures consumed by those wrappers.

SwiftShader uses its available host memory types. A separate controlled
DeviceAllocationBase seam verifies noncoherent predicates, map/unmap ownership,
and exact flush/invalidate forwarding; it is not hardware noncoherent coverage.
The workflow does not select an ICD. Only test launchers set VK_DRIVER_FILES.
