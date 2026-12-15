#ifndef VKW_IMAGEOWNED_HPP
#define VKW_IMAGEOWNED_HPP

#include <vkw/ImageTypes.hpp>
#include <vkw/ImageAllocation.hpp>


namespace vkw {

template <ImagePixelType ptype, ImageType itype, ImageArrayness iarr = SINGLE>
class Image : public BasicImage<ptype, itype, iarr>,
              public ImageRestInterface,
              public AllocatedImage {
public:
  Image(DeviceAllocator &allocator, const AllocationCreateInfo &allocCreateInfo,
        VkFormat format, uint32_t width, uint32_t height, uint32_t depth,
        uint32_t layers, uint32_t mipLevels, VkImageUsageFlags usage,
        VkImageCreateFlags flags = 0,
        SharingInfo const &sharingInfo = {}) noexcept(ExceptionsDisabled)
      : BasicImage<ptype, itype, iarr>(format, width, height, depth, layers),
        ImageRestInterface(VK_SAMPLE_COUNT_1_BIT, mipLevels, usage, flags,
                           VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_TILING_OPTIMAL,
                           sharingInfo),
        AllocatedImage(allocator, allocCreateInfo) {}
};

} // namespace vkw
#endif // VKW_IMAGEOWNED_HPP
