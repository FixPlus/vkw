#ifndef VKW_STAGINGIMAGE_HPP
#define VKW_STAGINGIMAGE_HPP

#include <span>
#include <vkw/ImageAllocation.hpp>
#include <vkw/ImageTypes.hpp>

namespace vkw {
class StagingImageUnsupported : public Error {
public:
  explicit StagingImageUnsupported(std::string_view message) : Error(message) {}
  std::string_view codeString() const noexcept override {
    return "Unsupported staging image";
  }
};

// Owns a persistently mapped, single-plane linear image. Rows may be padded;
// subresourceLayout() describes offsets/pitches into the mapped allocation.
class StagingImage : public BasicImage<COLOR, I2D, SINGLE>,
                     public ImageRestInterface,
                     public AllocatedImage {
public:
  StagingImage(DeviceAllocator &allocator, VkFormat colorFormat, uint32_t width,
               uint32_t height) noexcept(ExceptionsDisabled)
      : BasicImage<COLOR, I2D, SINGLE>(colorFormat, width, height, 1, 1),
        ImageRestInterface(VK_SAMPLE_COUNT_1_BIT, 1, Usage, 0,
                           VK_IMAGE_LAYOUT_PREINITIALIZED,
                           VK_IMAGE_TILING_LINEAR, SharingInfo{}),
        AllocatedImage(allocator, checkedAllocation(allocator, colorFormat,
                                                    width, height)) {
    const VkImageSubresource subresource{VK_IMAGE_ASPECT_COLOR_BIT, 0, 0};
    allocator.parent().core<1, 0>().vkGetImageSubresourceLayout(
        allocator.parent(), static_cast<VkImage>(*this), &subresource,
        &m_layout);
    if (!mappable())
      postError(
          StagingImageUnsupported("Linear image has no host-visible memory"));
    if (mapped().empty())
      AllocatedImage::map();
    if (mapped().empty() || !m_layout.rowPitch ||
        m_layout.offset > allocationSize() ||
        m_layout.size > allocationSize() - m_layout.offset)
      postError(StagingImageUnsupported(
          "Linear image returned an unusable mapped layout"));
  }
  operator VkImage() const noexcept override {
    return AllocatedImage::operator VkImage();
  }
  std::span<unsigned char> mapped() const noexcept {
    return AllocatedImage::mapped<unsigned char>();
  }
  const VkSubresourceLayout &subresourceLayout() const noexcept {
    return m_layout;
  }
  void flush() noexcept(ExceptionsDisabled) {
    AllocatedImage::flush(0, VK_WHOLE_SIZE);
  }
  void invalidate() noexcept(ExceptionsDisabled) {
    AllocatedImage::invalidate(0, VK_WHOLE_SIZE);
  }

private:
  static constexpr VkImageUsageFlags Usage =
      VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
  static bool multiPlane(VkFormat format) noexcept {
    switch (format) {
#define VKW_MULTIPLANE_FORMAT(name)                                            \
  case name:                                                                   \
    return true;
#include <vkw/FormatMap.inc>
#undef VKW_MULTIPLANE_FORMAT
    default:
      return false;
    }
  }
  static AllocationCreateInfo
  checkedAllocation(DeviceAllocator &allocator, VkFormat format, uint32_t width,
                    uint32_t height) noexcept(ExceptionsDisabled) {
    if (multiPlane(format))
      postError(StagingImageUnsupported(
          "Staging images require a single-plane color format"));
    auto &device = allocator.parent();
    VkImageFormatProperties caps{};
    auto result =
        device.parent().core<1, 0>().vkGetPhysicalDeviceImageFormatProperties(
            device.physicalDevice(), format, VK_IMAGE_TYPE_2D,
            VK_IMAGE_TILING_LINEAR, Usage, 0, &caps);
    if (result == VK_ERROR_FORMAT_NOT_SUPPORTED)
      postError(
          StagingImageUnsupported("Linear staging format is unsupported for "
                                  "transfer source/destination usage"));
    VK_CHECK_RESULT(result)
    if (width > caps.maxExtent.width || height > caps.maxExtent.height ||
        caps.maxExtent.depth < 1 || caps.maxMipLevels < 1 ||
        caps.maxArrayLayers < 1 || !(caps.sampleCounts & VK_SAMPLE_COUNT_1_BIT))
      postError(StagingImageUnsupported(
          "Staging image dimensions exceed linear format capabilities"));
    return {.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT |
                     VMA_ALLOCATION_CREATE_MAPPED_BIT,
            .usage = VMA_MEMORY_USAGE_AUTO_PREFER_HOST,
            .requiredFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,
            .preferredFlags = VK_MEMORY_PROPERTY_HOST_COHERENT_BIT |
                              VK_MEMORY_PROPERTY_HOST_CACHED_BIT};
  }
  VkSubresourceLayout m_layout{};
};
} // namespace vkw
#endif // VKW_STAGINGIMAGE_HPP
