#ifndef VKW_SWAPCHAINIMAGE_HPP
#define VKW_SWAPCHAINIMAGE_HPP

#include <vkw/ImageTypes.hpp>
#include <vkw/ImageAllocation.hpp>


namespace vkw {

class SwapChainImage : public BasicImage<COLOR, I2D, ARRAY>,
                       public NonOwingImage {
public:
private:
  friend class SwapChain;
  SwapChainImage(VkImage swapChainImage, VkFormat surfaceFormat, uint32_t width,
                 uint32_t height, uint32_t layers,
                 VkImageUsageFlags usage) noexcept(ExceptionsDisabled)
      : ImageInterface(), BasicImage<COLOR, I2D, ARRAY>(surfaceFormat, width,
                                                        height, 1, layers),
        NonOwingImage(swapChainImage) {
    m_createInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    m_createInfo.mipLevels = 1;
    m_createInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    m_createInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    m_createInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    m_createInfo.usage = usage;
  }
};

} // namespace vkw
#endif // VKW_SWAPCHAINIMAGE_HPP
