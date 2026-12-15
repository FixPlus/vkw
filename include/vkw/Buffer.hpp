#ifndef VKRENDERER_BUFFER_HPP
#define VKRENDERER_BUFFER_HPP

#include <vkw/Allocation.hpp>
#include <limits>
#include <type_traits>

namespace vkw {

// Owns allocation storage and scalar metadata. Creation pointers are consumed
// synchronously; mapped spans borrow storage and require host/GPU synchronization.
class BufferBase : public Allocation<VkBuffer>, public ReferenceGuard {
public:
  BufferBase(
      DeviceAllocator &allocator, VkBufferCreateInfo const &createInfo,
      AllocationCreateInfo const &allocCreateInfo) noexcept(ExceptionsDisabled)
      : Allocation<VkBuffer>(allocator, allocCreateInfo, createInfo),
        m_createInfo{.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
                     .size = createInfo.size,
                     .usage = createInfo.usage,
                     .sharingMode = createInfo.sharingMode} {}

  auto bufferSize() const noexcept { return m_createInfo.size; }

  operator VkBuffer() const noexcept { return handle(); }

  VkBufferUsageFlags usage() const noexcept { return m_createInfo.usage; }

  bool canBeCopySrc() const noexcept {
    return (m_createInfo.usage & VK_BUFFER_USAGE_TRANSFER_SRC_BIT) != 0;
  }

  bool canBeCopyDst() const noexcept {
    return (m_createInfo.usage & VK_BUFFER_USAGE_TRANSFER_DST_BIT) != 0;
  }

  bool isVertexBuffer() const noexcept {
    return (m_createInfo.usage & VK_BUFFER_USAGE_VERTEX_BUFFER_BIT) != 0;
  }

  bool isIndexBuffer() const noexcept {
    return (m_createInfo.usage & VK_BUFFER_USAGE_INDEX_BUFFER_BIT) != 0;
  }

  bool isUniformBuffer() const noexcept {
    return (m_createInfo.usage & VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT) != 0;
  }

  bool isStorageBuffer() const noexcept {
    return (m_createInfo.usage & VK_BUFFER_USAGE_STORAGE_BUFFER_BIT) != 0;
  }

protected:
  // Scalar metadata only. pNext and queue-family storage are borrowed solely
  // during allocation and are deliberately absent from this snapshot.
  VkBufferCreateInfo m_createInfo{};
};

template <typename T>
  requires std::is_trivially_copyable_v<T>
class Buffer : public BufferBase {
public:
  Buffer(DeviceAllocator &allocator, uint64_t count, VkBufferUsageFlags usage,
         AllocationCreateInfo const &allocCreateInfo,
         SharingInfo const &sharingInfo = {}) noexcept(ExceptionsDisabled)
      : BufferBase(allocator, m_fillInfo(count, usage, sharingInfo),
                   allocCreateInfo),
        m_count(count) {}

  std::span<T> mapped() const noexcept { return Allocation<VkBuffer>::template mapped<T>(); }

  uint64_t size() const noexcept { return m_count; }

private:
  static VkBufferCreateInfo m_fillInfo(uint64_t count, VkBufferUsageFlags usage,
                                SharingInfo const &sharingInfo) noexcept(ExceptionsDisabled) {
    if (!count || count > (std::numeric_limits<VkDeviceSize>::max)() / sizeof(T))
      postError(LogicError("Buffer element count must be nonzero and fit VkDeviceSize"));
    VkBufferCreateInfo createInfo{};
    createInfo.size = count * sizeof(T);
    createInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    createInfo.sharingMode = sharingInfo.sharingMode();
    if (sharingInfo.sharingMode() != VK_SHARING_MODE_EXCLUSIVE) {
      createInfo.pQueueFamilyIndices = sharingInfo.queueFamilies().data();
      createInfo.queueFamilyIndexCount = sharingInfo.queueFamilies().size();
    }
    createInfo.usage = usage;
    createInfo.pNext = nullptr;
    return createInfo;
  }
  uint64_t m_count;
};

} // namespace vkw
#endif // VKRENDERER_BUFFER_HPP
