#include <gtest/gtest.h>
#include <vkw/Buffer.hpp>
#include "DeviceFixture.hpp"

namespace {
using BufferTest = DeviceFixture;
void inspect(const vkw::Buffer<uint32_t> &buffer, uint64_t count, VkBufferUsageFlags usage) {
  EXPECT_EQ(buffer.size(), count);
  EXPECT_EQ(buffer.bufferSize(), count * sizeof(uint32_t));
  EXPECT_EQ(buffer.usage(), usage);
  EXPECT_EQ(buffer.canBeCopySrc(), bool(usage & VK_BUFFER_USAGE_TRANSFER_SRC_BIT));
  EXPECT_EQ(buffer.canBeCopyDst(), bool(usage & VK_BUFFER_USAGE_TRANSFER_DST_BIT));
  EXPECT_EQ(buffer.isVertexBuffer(), bool(usage & VK_BUFFER_USAGE_VERTEX_BUFFER_BIT));
  EXPECT_EQ(buffer.isIndexBuffer(), bool(usage & VK_BUFFER_USAGE_INDEX_BUFFER_BIT));
  EXPECT_EQ(buffer.isUniformBuffer(), bool(usage & VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT));
  EXPECT_EQ(buffer.isStorageBuffer(), bool(usage & VK_BUFFER_USAGE_STORAGE_BUFFER_BIT));
}
TEST_F(BufferTest, RetainsCreationMetadataAcrossMoves) {
  auto allocator = vkw::DeviceAllocator::createDefault(*device);
  vkw::AllocationCreateInfo allocation{};
  allocation.usage = VMA_MEMORY_USAGE_AUTO;
  for (auto usage : {VkBufferUsageFlags{VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT},
                     VkBufferUsageFlags{VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT},
                     VkBufferUsageFlags{VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT}}) {
    for (uint64_t count : {uint64_t{1}, uint64_t{37}, uint64_t{1024}}) {
      vkw::Buffer<uint32_t> original(*allocator, count, usage, allocation, vkw::SharingInfo{});
      inspect(original, count, usage);
      auto moved = std::move(original);
      inspect(moved, count, usage);
      vkw::Buffer<uint32_t> assigned(*allocator, 2, VK_BUFFER_USAGE_TRANSFER_DST_BIT, allocation);
      assigned = std::move(moved);
      inspect(assigned, count, usage);
    }
  }
}
} // namespace
