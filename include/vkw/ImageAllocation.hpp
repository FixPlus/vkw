#ifndef VKW_IMAGEALLOCATION_HPP
#define VKW_IMAGEALLOCATION_HPP

#include <vkw/Allocation.hpp>
#include <vkw/ImageMetadata.hpp>

#include <memory>

namespace vkw {

class AllocatedImage : public Allocation<VkImage>,
                       virtual public ImageInterface {
public:
  AllocatedImage(
      DeviceAllocator &allocator,
      const AllocationCreateInfo &allocCreateInfo) noexcept(ExceptionsDisabled)
      : Allocation<VkImage>(allocator, allocCreateInfo, m_createInfo) {}

  operator VkImage() const noexcept override { return handle(); }
};

class NonOwingImage : virtual public ImageInterface {
public:
  NonOwingImage(VkImage image) noexcept : m_image(image) {}

  operator VkImage() const noexcept override { return m_image; }

private:
  VkImage m_image;
};

// Preferred spelling; keep the original public class name compatible.
using NonOwningImage = NonOwingImage;

} // namespace vkw
#endif // VKW_IMAGEALLOCATION_HPP
