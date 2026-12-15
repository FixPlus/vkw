#ifndef VKW_STAGINGIMAGE_HPP
#define VKW_STAGINGIMAGE_HPP

#include <vkw/ImageTypes.hpp>
#include <vkw/ImageAllocation.hpp>

#include <span>

namespace vkw {

class StagingImage : public BasicImage<COLOR, I2D, SINGLE>,
                     public ImageRestInterface,
                     private AllocatedImage {
public:
  StagingImage(DeviceAllocator& allocator, VkFormat colorFormat, uint32_t width,
               uint32_t height) noexcept(ExceptionsDisabled)
      : BasicImage<COLOR, I2D, SINGLE>(colorFormat, width, height, 1, 1),
        ImageRestInterface(VK_SAMPLE_COUNT_1_BIT, 1,
                           VK_IMAGE_USAGE_TRANSFER_DST_BIT |
                               VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                           0, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_TILING_LINEAR,
                           SharingInfo{}),
        AllocatedImage(allocator,
                       AllocationCreateInfo{
                        /// TODO: re-fill
                        /*.flags = VMA_ALLOCATION_CREATE_MAPPED_BIT,
                        .usage = VMA_MEMORY_USAGE_CPU_TO_GPU,
                        .requiredFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT*/}) {
  }

  std::span<unsigned char> mapped() noexcept {
    return AllocatedImage::mapped<unsigned char>();
  }

  void flush() noexcept(ExceptionsDisabled) {
    AllocatedImage::flush(0, VK_WHOLE_SIZE);
  }

  void invalidate() noexcept(ExceptionsDisabled) {
    AllocatedImage::invalidate(0, VK_WHOLE_SIZE);
  }
};

} // namespace vkw
#endif // VKW_STAGINGIMAGE_HPP
