#ifndef VKW_IMAGEMETADATA_HPP
#define VKW_IMAGEMETADATA_HPP

#include <vkw/Vulkan.hpp>

#include <memory>
#include <utility>
#include <vector>

namespace vkw {

class ImageInterface : public ReferenceGuard {
public:
  explicit ImageInterface(VkImageUsageFlags usage = 0) noexcept {
    m_createInfo.usage = usage;
    m_createInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    m_createInfo.pNext = nullptr;
    m_createInfo.arrayLayers =
        1; // default parameter, maybe overridden by child classes
  }

  ImageInterface(const ImageInterface &) = default;
  ImageInterface &operator=(const ImageInterface &) = default;
  ImageInterface(ImageInterface &&another) noexcept
      : ReferenceGuard(std::move(another)), m_createInfo(another.m_createInfo),
        m_queueFamilies(another.m_queueFamilies) {}
  ImageInterface &operator=(ImageInterface &&another) noexcept {
    if (this == &another)
      return *this;
    ReferenceGuard::operator=(std::move(another));
    m_createInfo = another.m_createInfo;
    // Metadata can be a repeated virtual base during assignment. Share an
    // immutable snapshot so repeated moves cannot empty its pointer owner.
    m_queueFamilies = another.m_queueFamilies;
    return *this;
  }

  VkImageUsageFlags usage() const noexcept { return m_createInfo.usage; }

  VkFormat format() const noexcept { return m_createInfo.format; }

  VkExtent3D rawExtents() const noexcept { return m_createInfo.extent; }

  VkImageType type() const noexcept { return m_createInfo.imageType; }

  uint32_t mipLevels() const noexcept { return m_createInfo.mipLevels; }

  VkImageSubresourceRange completeSubresourceRange() const noexcept {
    VkImageSubresourceRange ret{};
    ret.baseMipLevel = 0;
    ret.levelCount = m_createInfo.mipLevels;
    ret.aspectMask = isDepthFormat(format()) ? VK_IMAGE_ASPECT_DEPTH_BIT
                                             : VK_IMAGE_ASPECT_COLOR_BIT;
    if (format() == VK_FORMAT_S8_UINT)
      ret.aspectMask = VK_IMAGE_ASPECT_STENCIL_BIT;
    if (format() == VK_FORMAT_D16_UNORM_S8_UINT ||
        format() == VK_FORMAT_D24_UNORM_S8_UINT ||
        format() == VK_FORMAT_D32_SFLOAT_S8_UINT)
      ret.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT;
    ret.baseArrayLayer = 0;
    ret.layerCount = m_createInfo.arrayLayers;
    return ret;
  }

  virtual operator VkImage() const noexcept = 0;

  static bool isDepthFormat(VkFormat format) noexcept {
    switch (format) {
    case VK_FORMAT_D16_UNORM:
    case VK_FORMAT_D16_UNORM_S8_UINT:
    case VK_FORMAT_X8_D24_UNORM_PACK32:
    case VK_FORMAT_D24_UNORM_S8_UINT:
    case VK_FORMAT_D32_SFLOAT_S8_UINT:
    case VK_FORMAT_D32_SFLOAT:
    case VK_FORMAT_S8_UINT:
      return true;
    default:
      return false;
    }
  }

  static bool isColorFormat(VkFormat format) noexcept {
    return !isDepthFormat(format);
  }

  const VkImageCreateInfo &fullInfo() const { return m_createInfo; }

protected:
  VkImageCreateInfo m_createInfo{};
  // Immutable queue-family snapshots are shared by metadata copies/moves.
  std::shared_ptr<const std::vector<uint32_t>> m_queueFamilies;
};

inline bool operator==(VkImageSubresourceRange const &lhs,
                       VkImageSubresourceRange const &rhs) noexcept {
  return lhs.levelCount == rhs.levelCount && lhs.layerCount == rhs.layerCount &&
         lhs.baseMipLevel == rhs.baseMipLevel &&
         lhs.baseArrayLayer == rhs.baseArrayLayer &&
         lhs.aspectMask == rhs.aspectMask;
}

inline bool operator==(VkComponentMapping const &lhs,
                       VkComponentMapping const &rhs) noexcept {
  return lhs.r == rhs.r && lhs.g == rhs.g && lhs.b == rhs.b && lhs.a == rhs.a;
}

inline bool operator==(VkImageViewCreateInfo const &lhs,
                       VkImageViewCreateInfo const &rhs) noexcept {
  return lhs.image == rhs.image &&
         lhs.subresourceRange == rhs.subresourceRange &&
         lhs.flags == rhs.flags && lhs.format == rhs.format &&
         lhs.viewType == rhs.viewType && lhs.components == rhs.components;
}

namespace __detail {

inline unsigned m_FormatRedBits(VkFormat format) noexcept {
  switch (format) {
  case VK_FORMAT_R8G8B8A8_UINT:
  case VK_FORMAT_R8G8B8A8_SNORM:
  case VK_FORMAT_R8G8B8A8_SSCALED:
  case VK_FORMAT_R8G8B8A8_UNORM:
  case VK_FORMAT_R8G8B8A8_SINT:
  case VK_FORMAT_R8G8B8A8_USCALED:
  case VK_FORMAT_R8G8B8A8_SRGB:
  case VK_FORMAT_R8G8B8_SINT:
  case VK_FORMAT_R8G8B8_SNORM:
  case VK_FORMAT_R8G8B8_SRGB:
  case VK_FORMAT_R8G8B8_UINT:
  case VK_FORMAT_R8G8B8_USCALED:
  case VK_FORMAT_R8G8B8_UNORM:
  case VK_FORMAT_R8G8B8_SSCALED:
  case VK_FORMAT_R8G8_SINT:
  case VK_FORMAT_R8G8_SNORM:
  case VK_FORMAT_R8G8_SRGB:
  case VK_FORMAT_R8G8_UINT:
  case VK_FORMAT_R8G8_USCALED:
  case VK_FORMAT_R8G8_UNORM:
  case VK_FORMAT_R8G8_SSCALED:
  case VK_FORMAT_R8_SINT:
  case VK_FORMAT_R8_SNORM:
  case VK_FORMAT_R8_SRGB:
  case VK_FORMAT_R8_UINT:
  case VK_FORMAT_R8_USCALED:
  case VK_FORMAT_R8_UNORM:
  case VK_FORMAT_R8_SSCALED:
    return 8;
  case VK_FORMAT_R16G16B16A16_UINT:
  case VK_FORMAT_R16G16B16A16_SNORM:
  case VK_FORMAT_R16G16B16A16_SSCALED:
  case VK_FORMAT_R16G16B16A16_UNORM:
  case VK_FORMAT_R16G16B16A16_SINT:
  case VK_FORMAT_R16G16B16A16_USCALED:
  case VK_FORMAT_R16G16B16_SINT:
  case VK_FORMAT_R16G16B16_SNORM:
  case VK_FORMAT_R16G16B16_UINT:
  case VK_FORMAT_R16G16B16_USCALED:
  case VK_FORMAT_R16G16B16_UNORM:
  case VK_FORMAT_R16G16B16_SSCALED:
  case VK_FORMAT_R16G16_SINT:
  case VK_FORMAT_R16G16_SNORM:
  case VK_FORMAT_R16G16_UINT:
  case VK_FORMAT_R16G16_USCALED:
  case VK_FORMAT_R16G16_UNORM:
  case VK_FORMAT_R16G16_SSCALED:
  case VK_FORMAT_R16_SINT:
  case VK_FORMAT_R16_SNORM:
  case VK_FORMAT_R16_UINT:
  case VK_FORMAT_R16_USCALED:
  case VK_FORMAT_R16_UNORM:
  case VK_FORMAT_R16_SSCALED:
    return 16;
  case VK_FORMAT_B10G11R11_UFLOAT_PACK32:
    return 11;
  default:
    return 0;
  }
  return 0;
}
inline unsigned m_FormatGreenBits(VkFormat format) noexcept {
  switch (format) {
  case VK_FORMAT_R8G8B8A8_UINT:
  case VK_FORMAT_R8G8B8A8_SNORM:
  case VK_FORMAT_R8G8B8A8_SSCALED:
  case VK_FORMAT_R8G8B8A8_UNORM:
  case VK_FORMAT_R8G8B8A8_SINT:
  case VK_FORMAT_R8G8B8A8_USCALED:
  case VK_FORMAT_R8G8B8A8_SRGB:
  case VK_FORMAT_R8G8B8_SINT:
  case VK_FORMAT_R8G8B8_SNORM:
  case VK_FORMAT_R8G8B8_SRGB:
  case VK_FORMAT_R8G8B8_UINT:
  case VK_FORMAT_R8G8B8_USCALED:
  case VK_FORMAT_R8G8B8_UNORM:
  case VK_FORMAT_R8G8B8_SSCALED:
  case VK_FORMAT_R8G8_SINT:
  case VK_FORMAT_R8G8_SNORM:
  case VK_FORMAT_R8G8_SRGB:
  case VK_FORMAT_R8G8_UINT:
  case VK_FORMAT_R8G8_USCALED:
  case VK_FORMAT_R8G8_UNORM:
  case VK_FORMAT_R8G8_SSCALED:
    return 8;
  case VK_FORMAT_R16G16B16A16_UINT:
  case VK_FORMAT_R16G16B16A16_SNORM:
  case VK_FORMAT_R16G16B16A16_SSCALED:
  case VK_FORMAT_R16G16B16A16_UNORM:
  case VK_FORMAT_R16G16B16A16_SINT:
  case VK_FORMAT_R16G16B16A16_USCALED:
  case VK_FORMAT_R16G16B16_SINT:
  case VK_FORMAT_R16G16B16_SNORM:
  case VK_FORMAT_R16G16B16_UINT:
  case VK_FORMAT_R16G16B16_USCALED:
  case VK_FORMAT_R16G16B16_UNORM:
  case VK_FORMAT_R16G16B16_SSCALED:
  case VK_FORMAT_R16G16_SINT:
  case VK_FORMAT_R16G16_SNORM:
  case VK_FORMAT_R16G16_UINT:
  case VK_FORMAT_R16G16_USCALED:
  case VK_FORMAT_R16G16_UNORM:
  case VK_FORMAT_R16G16_SSCALED:
    return 16;
  case VK_FORMAT_B10G11R11_UFLOAT_PACK32:
    return 11;
  case VK_FORMAT_R8_SINT:
  case VK_FORMAT_R8_SNORM:
  case VK_FORMAT_R8_SRGB:
  case VK_FORMAT_R8_UINT:
  case VK_FORMAT_R8_USCALED:
  case VK_FORMAT_R8_UNORM:
  case VK_FORMAT_R8_SSCALED:
  case VK_FORMAT_R16_SINT:
  case VK_FORMAT_R16_SNORM:
  case VK_FORMAT_R16_UINT:
  case VK_FORMAT_R16_USCALED:
  case VK_FORMAT_R16_UNORM:
  case VK_FORMAT_R16_SSCALED:
    return 0;

  default:
    return 0;
  }
  return 0;
}
inline unsigned m_FormatBlueBits(VkFormat format) noexcept {
  switch (format) {
  case VK_FORMAT_R8G8B8A8_UINT:
  case VK_FORMAT_R8G8B8A8_SNORM:
  case VK_FORMAT_R8G8B8A8_SSCALED:
  case VK_FORMAT_R8G8B8A8_UNORM:
  case VK_FORMAT_R8G8B8A8_SINT:
  case VK_FORMAT_R8G8B8A8_USCALED:
  case VK_FORMAT_R8G8B8A8_SRGB:
  case VK_FORMAT_R8G8B8_SINT:
  case VK_FORMAT_R8G8B8_SNORM:
  case VK_FORMAT_R8G8B8_SRGB:
  case VK_FORMAT_R8G8B8_UINT:
  case VK_FORMAT_R8G8B8_USCALED:
  case VK_FORMAT_R8G8B8_UNORM:
  case VK_FORMAT_R8G8B8_SSCALED:
    return 8;

  case VK_FORMAT_R8_SSCALED:
  case VK_FORMAT_R16G16B16A16_UINT:
  case VK_FORMAT_R16G16B16A16_SNORM:
  case VK_FORMAT_R16G16B16A16_SSCALED:
  case VK_FORMAT_R16G16B16A16_UNORM:
  case VK_FORMAT_R16G16B16A16_SINT:
  case VK_FORMAT_R16G16B16A16_USCALED:
  case VK_FORMAT_R16G16B16_SINT:
  case VK_FORMAT_R16G16B16_SNORM:
  case VK_FORMAT_R16G16B16_UINT:
  case VK_FORMAT_R16G16B16_USCALED:
  case VK_FORMAT_R16G16B16_UNORM:
  case VK_FORMAT_R16G16B16_SSCALED:
    return 16;
  case VK_FORMAT_B10G11R11_UFLOAT_PACK32:
    return 10;
  case VK_FORMAT_R8G8_SINT:
  case VK_FORMAT_R8G8_SNORM:
  case VK_FORMAT_R8G8_SRGB:
  case VK_FORMAT_R8G8_UINT:
  case VK_FORMAT_R8G8_USCALED:
  case VK_FORMAT_R8G8_UNORM:
  case VK_FORMAT_R8G8_SSCALED:
  case VK_FORMAT_R8_SINT:
  case VK_FORMAT_R8_SNORM:
  case VK_FORMAT_R8_SRGB:
  case VK_FORMAT_R8_UINT:
  case VK_FORMAT_R8_USCALED:
  case VK_FORMAT_R8_UNORM:
  case VK_FORMAT_R16G16_SINT:
  case VK_FORMAT_R16G16_SNORM:
  case VK_FORMAT_R16G16_UINT:
  case VK_FORMAT_R16G16_USCALED:
  case VK_FORMAT_R16G16_UNORM:
  case VK_FORMAT_R16G16_SSCALED:
  case VK_FORMAT_R16_SINT:
  case VK_FORMAT_R16_SNORM:
  case VK_FORMAT_R16_UINT:
  case VK_FORMAT_R16_USCALED:
  case VK_FORMAT_R16_UNORM:
  case VK_FORMAT_R16_SSCALED:
    return 0;
  default:
    return 0;
  }
  return 0;
}
inline unsigned m_FormatAlphaBits(VkFormat format) noexcept {
  switch (format) {
  case VK_FORMAT_R8G8B8A8_UINT:
  case VK_FORMAT_R8G8B8A8_SNORM:
  case VK_FORMAT_R8G8B8A8_SSCALED:
  case VK_FORMAT_R8G8B8A8_UNORM:
  case VK_FORMAT_R8G8B8A8_SINT:
  case VK_FORMAT_R8G8B8A8_USCALED:
  case VK_FORMAT_R8G8B8A8_SRGB:
    return 8;
  case VK_FORMAT_R16G16B16A16_UINT:
  case VK_FORMAT_R16G16B16A16_SNORM:
  case VK_FORMAT_R16G16B16A16_SSCALED:
  case VK_FORMAT_R16G16B16A16_UNORM:
  case VK_FORMAT_R16G16B16A16_SINT:
  case VK_FORMAT_R16G16B16A16_USCALED:
    return 16;
  case VK_FORMAT_R8G8B8_SINT:
  case VK_FORMAT_R8G8B8_SNORM:
  case VK_FORMAT_R8G8B8_SRGB:
  case VK_FORMAT_R8G8B8_UINT:
  case VK_FORMAT_R8G8B8_USCALED:
  case VK_FORMAT_R8G8B8_UNORM:
  case VK_FORMAT_R8G8B8_SSCALED:
  case VK_FORMAT_R8G8_SINT:
  case VK_FORMAT_R8G8_SNORM:
  case VK_FORMAT_R8G8_SRGB:
  case VK_FORMAT_R8G8_UINT:
  case VK_FORMAT_R8G8_USCALED:
  case VK_FORMAT_R8G8_UNORM:
  case VK_FORMAT_R8G8_SSCALED:
  case VK_FORMAT_R8_SINT:
  case VK_FORMAT_R8_SNORM:
  case VK_FORMAT_R8_SRGB:
  case VK_FORMAT_R8_UINT:
  case VK_FORMAT_R8_USCALED:
  case VK_FORMAT_R8_UNORM:
  case VK_FORMAT_R8_SSCALED:
  case VK_FORMAT_R16G16B16_SINT:
  case VK_FORMAT_R16G16B16_SNORM:
  case VK_FORMAT_R16G16B16_UINT:
  case VK_FORMAT_R16G16B16_USCALED:
  case VK_FORMAT_R16G16B16_UNORM:
  case VK_FORMAT_R16G16B16_SSCALED:
  case VK_FORMAT_R16G16_SINT:
  case VK_FORMAT_R16G16_SNORM:
  case VK_FORMAT_R16G16_UINT:
  case VK_FORMAT_R16G16_USCALED:
  case VK_FORMAT_R16G16_UNORM:
  case VK_FORMAT_R16G16_SSCALED:
  case VK_FORMAT_R16_SINT:
  case VK_FORMAT_R16_SNORM:
  case VK_FORMAT_R16_UINT:
  case VK_FORMAT_R16_USCALED:
  case VK_FORMAT_R16_UNORM:
  case VK_FORMAT_R16_SSCALED:
  case VK_FORMAT_B10G11R11_UFLOAT_PACK32:
    return 0;
  default:
    return 0;
  }
  return 0;
}
inline unsigned m_FormatDepthBits(VkFormat format) noexcept {
  switch (format) {
  case VK_FORMAT_D16_UNORM:
  case VK_FORMAT_D16_UNORM_S8_UINT:
    return 16;
  case VK_FORMAT_X8_D24_UNORM_PACK32:
  case VK_FORMAT_D24_UNORM_S8_UINT:
    return 24;
  case VK_FORMAT_D32_SFLOAT_S8_UINT:
  case VK_FORMAT_D32_SFLOAT:
    return 32;
  case VK_FORMAT_S8_UINT:
    return 0;
  default:
    return 0;
  }
  return 0;
}
inline unsigned m_FormatStencilBits(VkFormat format) noexcept {
  switch (format) {

  case VK_FORMAT_D16_UNORM_S8_UINT:
  case VK_FORMAT_S8_UINT:
  case VK_FORMAT_D24_UNORM_S8_UINT:
  case VK_FORMAT_D32_SFLOAT_S8_UINT:
    return 8;
  case VK_FORMAT_X8_D24_UNORM_PACK32:
  case VK_FORMAT_D16_UNORM:
  case VK_FORMAT_D32_SFLOAT:
    return 0;
  default:
    return 0;
  }
  return 0;
}

} // namespace __detail

} // namespace vkw
#endif // VKW_IMAGEMETADATA_HPP
