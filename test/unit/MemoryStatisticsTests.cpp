#include <gtest/gtest.h>
#include <vkw/Buffer.hpp>
#include "DeviceFixture.hpp"

namespace {
using MemoryStatisticsTest = DeviceFixture;
void checkSums(const vkw::DetailedAllocationStatistics &stats) {
  uint64_t heapCount = 0, typeCount = 0;
  VkDeviceSize heapBytes = 0, typeBytes = 0;
  for (const auto &heap : stats.heaps) {
    heapCount += heap.statistics.allocationCount;
    heapBytes += heap.statistics.allocationBytes;
    EXPECT_GE(heap.statistics.reservedBytes, heap.statistics.allocationBytes);
    EXPECT_LE(heap.remainingBudget, heap.budget);
  }
  for (const auto &type : stats.memoryTypes) {
    typeCount += type.statistics.allocationCount;
    typeBytes += type.statistics.allocationBytes;
    EXPECT_LT(type.heapIndex, stats.heaps.size());
    EXPECT_GE(type.statistics.reservedBytes, type.statistics.allocationBytes);
  }
  EXPECT_EQ(heapCount, stats.total.allocationCount);
  EXPECT_EQ(typeCount, stats.total.allocationCount);
  EXPECT_EQ(heapBytes, stats.total.allocationBytes);
  EXPECT_EQ(typeBytes, stats.total.allocationBytes);
  EXPECT_GE(stats.total.reservedBytes, stats.total.allocationBytes);
}
TEST_F(MemoryStatisticsTest, QueriesOwnedCountsAndBytesBeforeDuringAndAfterAllocations) {
  auto allocator = vkw::DeviceAllocator::createDefault(*device);
  auto before = allocator->getDetailedAllocationStatistics();
  const auto &properties = device->physicalDevice().memoryProperties();
  EXPECT_EQ(before.heaps.size(),properties.memoryHeapCount);
  EXPECT_EQ(before.memoryTypes.size(),properties.memoryTypeCount);
  EXPECT_EQ(before.total.allocationCount,0u);
  EXPECT_EQ(before.total.allocationBytes,0u);
  EXPECT_EQ(before.total.allocationSizeMin,0u);
  EXPECT_EQ(before.total.allocationSizeMax,0u);
  checkSums(before);
  for (uint32_t i=0;i<properties.memoryTypeCount;++i) {
    EXPECT_EQ(before.memoryTypes[i].heapIndex,properties.memoryTypes[i].heapIndex);
    EXPECT_EQ(before.memoryTypes[i].properties,properties.memoryTypes[i].propertyFlags);
  }
  vkw::DetailedAllocationStatistics retained;
  {
    vkw::AllocationCreateInfo memory{.usage=VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};
    vkw::Buffer<uint32_t> first(*allocator,64,VK_BUFFER_USAGE_TRANSFER_DST_BIT,memory);
    vkw::Buffer<uint32_t> second(*allocator,129,VK_BUFFER_USAGE_TRANSFER_DST_BIT,memory);
    auto during = allocator->getDetailedAllocationStatistics();
    EXPECT_EQ(during.total.allocationCount,before.total.allocationCount+2);
    EXPECT_GE(during.total.allocationBytes,first.bufferSize()+second.bufferSize());
    EXPECT_GT(during.total.blockCount,0u);
    EXPECT_GT(during.total.allocationSizeMin,0u);
    EXPECT_GE(during.total.allocationSizeMax,during.total.allocationSizeMin);
    checkSums(during);
    retained = during;
  }
  auto after = allocator->getDetailedAllocationStatistics();
  EXPECT_EQ(after.total.allocationCount,before.total.allocationCount);
  EXPECT_EQ(after.total.allocationBytes,before.total.allocationBytes);
  EXPECT_EQ(after.total.allocationSizeMin,0u);
  checkSums(after);
  allocator.reset();
  // Returned values own storage and remain inspectable after allocator teardown.
  EXPECT_EQ(retained.total.allocationCount,2u);
  checkSums(retained);
}
} // namespace
