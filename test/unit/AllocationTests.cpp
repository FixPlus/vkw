#include <gtest/gtest.h>
#include <vkw/Allocation.hpp>
#include "DeviceFixture.hpp"

namespace {
class PropertyAllocation final : public vkw::DeviceAllocationBase {
public:
  explicit PropertyAllocation(VkMemoryPropertyFlags flags) : flags(flags) {}
  VkMemoryPropertyFlags properties() const noexcept override { return flags; }
  void map() noexcept(vkw::ExceptionsDisabled) override {}
  void unmap() noexcept override {}
  size_t size() const noexcept override { return 0; }
  void *mapped() const noexcept override { return nullptr; }
  void flush(VkDeviceSize, VkDeviceSize) noexcept(vkw::ExceptionsDisabled) override {}
  void invalidate(VkDeviceSize, VkDeviceSize) noexcept(vkw::ExceptionsDisabled) override {}
private:
  VkMemoryPropertyFlags flags;
};
class PropertyAllocator final : public vkw::DeviceAllocator {
public:
  PropertyAllocator(vkw::Device &device, VkMemoryPropertyFlags flags)
      : DeviceAllocator(device), flags(flags) {}
  vkw::AllocationStatistics getAllocationStatistics() const noexcept(vkw::ExceptionsDisabled) override { return {}; }
  vkw::DetailedAllocationStatistics getDetailedAllocationStatistics() const noexcept(vkw::ExceptionsDisabled) override { return {}; }
  void onFrame() override {}
private:
  std::pair<VkBuffer, std::unique_ptr<vkw::DeviceAllocationBase>>
  m_allocateBuffer(const vkw::AllocationCreateInfo &, const VkBufferCreateInfo &)
      noexcept(vkw::ExceptionsDisabled) override {
    return {VK_NULL_HANDLE, std::make_unique<PropertyAllocation>(flags)};
  }
  std::pair<VkImage, std::unique_ptr<vkw::DeviceAllocationBase>>
  m_allocateImage(const vkw::AllocationCreateInfo &, const VkImageCreateInfo &)
      noexcept(vkw::ExceptionsDisabled) override {
    return {VK_NULL_HANDLE, std::make_unique<PropertyAllocation>(flags)};
  }
  VkMemoryPropertyFlags flags;
};
using AllocationTest = DeviceFixture;
TEST_F(AllocationTest, HostMemoryPredicatesUsePropertyBits) {
  for (auto flags : {VkMemoryPropertyFlags{0},
                    VkMemoryPropertyFlags{VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT},
                    VkMemoryPropertyFlags{VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT},
                    VkMemoryPropertyFlags{VK_MEMORY_PROPERTY_HOST_COHERENT_BIT},
                    VkMemoryPropertyFlags{VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                          VK_MEMORY_PROPERTY_HOST_COHERENT_BIT}}) {
    PropertyAllocator allocator(*device, flags);
    vkw::Allocation<VkBuffer> allocation(allocator, {}, VkBufferCreateInfo{});
    EXPECT_EQ(allocation.mappable(), (flags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) != 0);
    EXPECT_EQ(allocation.coherent(), (flags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) != 0);
  }
}
} // namespace
