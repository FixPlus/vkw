#ifndef VKW_IMAGEVIEW_HPP
#define VKW_IMAGEVIEW_HPP

#include <vkw/Device.hpp>
#include <vkw/ImageTypes.hpp>

#include <memory>

namespace vkw {

// A view borrows its image: destroy the view after GPU completion and before
// the image. Framebuffers/descriptors do not transfer image ownership.
class ImageViewBase : public ReferenceGuard {
public:
  bool operator==(ImageViewBase const &another) const noexcept {
    return m_createInfo == another.m_createInfo;
  }

  virtual operator VkImageView() const noexcept = 0;

  VkFormat format() const noexcept { return m_createInfo.format; };

protected:
  explicit ImageViewBase(
      ImageInterface const *image = nullptr,
      VkFormat format = VK_FORMAT_MAX_ENUM, uint32_t baseMipLevel = 0,
      uint32_t levelCount = 1, VkComponentMapping componentMapping = {},
      VkImageViewCreateFlags flags = 0) noexcept(ExceptionsDisabled)
      : m_image(requireImage(image)) {
    m_createInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    m_createInfo.pNext = nullptr;
    m_createInfo.subresourceRange.baseMipLevel = baseMipLevel;
    m_createInfo.subresourceRange.levelCount = levelCount;
    m_createInfo.components = componentMapping;
    m_createInfo.flags = flags;
    m_createInfo.image = image->operator VkImage_T *();
    m_createInfo.format = format;
  }
  VkImageViewCreateInfo m_createInfo{};

private:
  static const ImageInterface &
  requireImage(const ImageInterface *image) noexcept(ExceptionsDisabled) {
    if (!image)
      postError(LogicError("Image view requires an image"));
    return *image;
  }
  StrongReference<const ImageInterface> m_image;
};

class ImageViewCreator : virtual public ImageViewBase {
protected:
  explicit ImageViewCreator(Device const &device) noexcept(ExceptionsDisabled)
      : m_imageView(
            [&]() {
              VkImageView ret{};
              VK_CHECK_RESULT(device.core<1, 0>().vkCreateImageView(
                  device, &m_createInfo, HostAllocator::get(), &ret));
              return ret;
            }(),
            ViewDestructor{device}) {}

  // Concrete views assign their virtual metadata base once, then transfer only
  // this handle. Assigning every intermediate base would repeat that transfer.
  void moveHandleFrom(ImageViewCreator &&another) noexcept {
    m_imageView = std::move(another.m_imageView);
  }

public:
  operator VkImageView() const noexcept override { return m_imageView.get(); };

private:
  struct ViewDestructor {
    StrongReference<Device const> device;
    void operator()(VkImageView view) {
      if (!view)
        return;
      device.get().core<1, 0>().vkDestroyImageView(device.get(), view,
                                                   HostAllocator::get());
    }
  };
  std::unique_ptr<VkImageView_T, ViewDestructor> m_imageView;
};

template <ImagePixelType ptype>
class ImageViewIPT : virtual public ImageViewBase {
protected:
  ImageViewIPT(VkFormat format) noexcept(ExceptionsDisabled) {
    if (format == VK_FORMAT_UNDEFINED || format == VK_FORMAT_MAX_ENUM)
      postError(LogicError("Image view format must be defined"));
    if constexpr (ptype == COLOR) {
      if (ImageInterface::isDepthFormat(format))
        postError(LogicError("Color view requires a color format"));
    } else if constexpr (ptype == DEPTH) {
      if (!ImageInterface::isDepthFormat(format) || format == VK_FORMAT_S8_UINT)
        postError(LogicError("Depth view requires a depth format"));
    } else {
      if (format != VK_FORMAT_D16_UNORM_S8_UINT &&
          format != VK_FORMAT_D24_UNORM_S8_UINT &&
          format != VK_FORMAT_D32_SFLOAT_S8_UINT)
        postError(LogicError("Depth/stencil view requires both aspects"));
    }
    m_createInfo.subresourceRange.aspectMask = ImageAspectVal<ptype>::value;
    m_createInfo.format = format;
  }
};

template <ImageViewType vtype>
class ImageViewVT : virtual public ImageViewBase {
public:
  unsigned layers() const noexcept {
    return m_createInfo.subresourceRange.layerCount;
  }
  unsigned baseLayer() const noexcept {
    return m_createInfo.subresourceRange.baseArrayLayer;
  }

  unsigned levels() const noexcept {
    return m_createInfo.subresourceRange.levelCount;
  }
  unsigned baseLevel() const noexcept {
    return m_createInfo.subresourceRange.baseMipLevel;
  }

protected:
  ImageViewVT() noexcept {
    m_createInfo.viewType = ImageViewTypeVal<vtype>::value;
  }
};

class ImageViewSubRange : virtual public ImageViewBase {
protected:
  ImageViewSubRange(unsigned baseLayer, unsigned layerCount,
                    unsigned baseMipLevel,
                    unsigned mipLevelCount) noexcept(ExceptionsDisabled) {
    if (!layerCount || !mipLevelCount)
      postError(LogicError("Image view range counts must be nonzero"));
    m_createInfo.subresourceRange.baseArrayLayer = baseLayer;
    m_createInfo.subresourceRange.layerCount = layerCount;
    m_createInfo.subresourceRange.baseMipLevel = baseMipLevel;
    m_createInfo.subresourceRange.levelCount = mipLevelCount;
  }
};

template <ImagePixelType ptype, ImageViewType vtype>
class ImageView : public ImageViewIPT<ptype>,
                  public ImageViewVT<vtype>,
                  public ImageViewSubRange,
                  public ImageViewCreator {
public:
  ImageView(ImageView &&) noexcept = default;
  ImageView &operator=(ImageView &&another) noexcept {
    if (this == &another)
      return *this;
    ImageViewBase::operator=(std::move(another));
    moveHandleFrom(std::move(another));
    return *this;
  }

  template <ImageType itype>
    requires CompatibleViewTypeC<itype, vtype>
  ImageView(Device const &device, BasicImage<ptype, itype, ARRAY> const &image,
            VkFormat format, unsigned baseLayer = 0, unsigned layerCount = 1,
            unsigned baseMipLevel = 0, unsigned mipLevels = 1,
            VkComponentMapping mapping =
                {
                    .r = VK_COMPONENT_SWIZZLE_IDENTITY,
                    .g = VK_COMPONENT_SWIZZLE_IDENTITY,
                    .b = VK_COMPONENT_SWIZZLE_IDENTITY,
                    .a = VK_COMPONENT_SWIZZLE_IDENTITY,
                },
            VkImageViewCreateFlags flags = 0) noexcept(ExceptionsDisabled)
      : ImageViewBase(&image, format, 0, 0, mapping, flags),
        ImageViewIPT<ptype>(format), ImageViewVT<vtype>(),
        ImageViewSubRange(baseLayer, layerCount, baseMipLevel, mipLevels),
        ImageViewCreator(device) {}

  template <ImageType itype>
    requires CompatibleViewTypeC<itype, vtype>
  ImageView(Device const &device, BasicImage<ptype, itype, SINGLE> const &image,
            VkFormat format, unsigned baseMipLevel = 0, unsigned mipLevels = 1,
            VkComponentMapping mapping =
                {
                    .r = VK_COMPONENT_SWIZZLE_IDENTITY,
                    .g = VK_COMPONENT_SWIZZLE_IDENTITY,
                    .b = VK_COMPONENT_SWIZZLE_IDENTITY,
                    .a = VK_COMPONENT_SWIZZLE_IDENTITY,
                },
            VkImageViewCreateFlags flags = 0) noexcept(ExceptionsDisabled)
      : ImageViewBase(&image, format, 0, 0, mapping, flags),
        ImageViewIPT<ptype>(format), ImageViewVT<vtype>(),
        ImageViewSubRange(0, 1, baseMipLevel, mipLevels),
        ImageViewCreator(device) {}
};

} // namespace vkw
#endif // VKW_IMAGEVIEW_HPP
