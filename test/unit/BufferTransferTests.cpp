#include <gtest/gtest.h>
#include "../workflows/BufferTransfer.hpp"
#include "DeviceFixture.hpp"
#include <array>

namespace {
using BufferTransferTest = DeviceFixture;
TEST_F(BufferTransferTest, UploadsCopiesAndReadsEveryElementThroughWrappers) {
  for (size_t count : {size_t{1}, size_t{65}, size_t{257}}) {
    std::vector<uint32_t> pattern(count);
    for (size_t i = 0; i < count; ++i) pattern[i] = uint32_t(i) * 0x9e3779b9u + 0x1234abcdu;
    auto actual = vkw::workflows::transferBuffer(*device, familyIndex, pattern);
    ASSERT_EQ(actual.size(), pattern.size());
    for (size_t i = 0; i < count; ++i) EXPECT_EQ(actual[i], pattern[i]) << i;
  }
}
struct MappingRecord {
  alignas(uint32_t) std::array<unsigned char, 16> bytes{};
  bool mapped = false;
  unsigned maps = 0, unmaps = 0, destroyed = 0;
  VkDeviceSize flushOffset = 0, flushSize = 0, invalidateOffset = 0, invalidateSize = 0;
};
class NoncoherentAllocation final : public vkw::DeviceAllocationBase {
public:
  explicit NoncoherentAllocation(MappingRecord &record) : record(record) {}
  ~NoncoherentAllocation() override { ++record.destroyed; }
  VkMemoryPropertyFlags properties() const noexcept override { return VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT; }
  void map() noexcept(vkw::ExceptionsDisabled) override { record.mapped = true; ++record.maps; }
  void unmap() noexcept override { record.mapped = false; ++record.unmaps; }
  size_t size() const noexcept override { return record.bytes.size(); }
  void *mapped() const noexcept override { return record.mapped ? record.bytes.data() : nullptr; }
  void flush(VkDeviceSize offset, VkDeviceSize size) noexcept(vkw::ExceptionsDisabled) override {
    record.flushOffset = offset; record.flushSize = size;
  }
  void invalidate(VkDeviceSize offset, VkDeviceSize size) noexcept(vkw::ExceptionsDisabled) override {
    record.invalidateOffset = offset; record.invalidateSize = size;
  }
private:
  MappingRecord &record;
};
class NoncoherentAllocator final : public vkw::DeviceAllocator {
public:
  NoncoherentAllocator(vkw::Device &device, MappingRecord &record) : DeviceAllocator(device), record(record) {}
  vkw::AllocationStatistics getAllocationStatistics() const noexcept(vkw::ExceptionsDisabled) override { return {}; }
  vkw::DetailedAllocationStatistics getDetailedAllocationStatistics() const noexcept(vkw::ExceptionsDisabled) override { return {}; }
  void onFrame() override {}
private:
  std::pair<VkBuffer, std::unique_ptr<vkw::DeviceAllocationBase>> m_allocateBuffer(
      const vkw::AllocationCreateInfo &, const VkBufferCreateInfo &) noexcept(vkw::ExceptionsDisabled) override {
    return {VK_NULL_HANDLE, std::make_unique<NoncoherentAllocation>(record)};
  }
  std::pair<VkImage, std::unique_ptr<vkw::DeviceAllocationBase>> m_allocateImage(
      const vkw::AllocationCreateInfo &, const VkImageCreateInfo &) noexcept(vkw::ExceptionsDisabled) override {
    return {VK_NULL_HANDLE, std::make_unique<NoncoherentAllocation>(record)};
  }
  MappingRecord &record;
};
TEST_F(BufferTransferTest, ForwardsNoncoherentMappingAndExactCacheRanges) {
  MappingRecord record;
  NoncoherentAllocator allocator(*device, record);
  {
    vkw::Buffer<uint32_t> buffer(allocator, 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT, {});
    EXPECT_TRUE(buffer.mappable());
    EXPECT_FALSE(buffer.coherent());
    EXPECT_TRUE(buffer.mapped().empty());
    buffer.map();
    ASSERT_EQ(buffer.mapped().size(), 4u);
    buffer.mapped()[2] = 0x1234abcdu;
    buffer.flush(8, 4);
    buffer.invalidate(8, 4);
    EXPECT_EQ(buffer.mapped()[2], 0x1234abcdu);
    buffer.unmap();
    EXPECT_TRUE(buffer.mapped().empty());
  }
  EXPECT_EQ(record.maps, 1u); EXPECT_EQ(record.unmaps, 1u); EXPECT_EQ(record.destroyed, 1u);
  EXPECT_EQ(record.flushOffset, 8u); EXPECT_EQ(record.flushSize, 4u);
  EXPECT_EQ(record.invalidateOffset, 8u); EXPECT_EQ(record.invalidateSize, 4u);
}
} // namespace
