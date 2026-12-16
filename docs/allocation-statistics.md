# Allocation statistics

The default VMA allocator returns owned DetailedAllocationStatistics snapshots.
Queries require the same external serialization as allocator mutation/onFrame;
they are not a cross-thread transaction with concurrent allocations. They work
in Debug and Release, including an allocator with no live allocations.

| Field | Meaning |
| --- | --- |
| total / heaps[i].statistics / memoryTypes[i].statistics | VMA totals, physical heap index and physical memory-type index respectively. |
| blockCount / reservedBytes | Device-memory blocks held by this allocator and their total size, including unused space. |
| allocationCount / allocationBytes | Live VMA allocations and their sizes, including driver-required allocation padding; not just logical resource payload bytes. |
| unusedRangeCount / unusedRangeSizeMin/Max | Free ranges within held blocks. Min/max are zero when the count is zero. |
| allocationSizeMin/Max | Smallest/largest live allocation, or zero when no allocations exist. |
| heaps[i].capacity / flags | Physical heap size and flags reported by the selected device. |
| heaps[i].usage / budget | VMA's usage estimate and budget cap; usage can include memory outside this allocator. Values may change independently of its live resources. |
| heaps[i].remainingBudget | max(budget - usage, 0), an estimate rather than a free-memory or future-allocation guarantee. |
| memoryTypes[i].heapIndex / properties | Corresponding physical type's heap index and memory-property flags. |

Destroying resources can leave cached/reserved blocks, so reservedBytes need not
return to zero. Counts/byte totals across the heap and memory-type arrays match
total for the serialized snapshot. Returned vectors/scalars do not borrow VMA
storage and remain usable after the allocator is destroyed.

For compatibility, the older AllocationStatistics::HeapInfo.used is usage and
its ambiguously named available field is the budget cap, not remaining free
memory. Existing values are preserved; use detailed remainingBudget for the
explicit subtraction. Custom DeviceAllocator implementations provide their own
snapshots. The C ABI runtime is unchanged; C++ clients rebuild with updated
headers for the completed value type.
