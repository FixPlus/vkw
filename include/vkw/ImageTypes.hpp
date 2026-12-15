#ifndef VKW_IMAGETYPES_HPP
#define VKW_IMAGETYPES_HPP

#include <vkw/Allocation.hpp>
#include <vkw/ImageMetadata.hpp>

#include <memory>
#include <type_traits>
#include <vector>

namespace vkw {

class ImageArray : virtual public ImageInterface {
public:
  ImageArray(unsigned arrayLayers) noexcept(ExceptionsDisabled) {
    if (!arrayLayers)
      postError(LogicError("Image array layer count must be nonzero"));
    m_createInfo.arrayLayers = arrayLayers;
  }

  unsigned layers() const noexcept { return m_createInfo.arrayLayers; }
};

class ImageSingle : virtual public ImageInterface {
public:
  ImageSingle(unsigned arrayLayers = 1) noexcept(ExceptionsDisabled) {
    if (arrayLayers != 1)
      postError(LogicError("SINGLE images require one layer; use ARRAY"));
    m_createInfo.arrayLayers = 1;
  }
};

enum ImageArrayness { SINGLE, ARRAY };

template <ImageArrayness iarr> struct ImageArraynessT {};

template <> struct ImageArraynessT<SINGLE> {
  using Type = ImageSingle;
};

template <> struct ImageArraynessT<ARRAY> {
  using Type = ImageArray;
};

template <typename T>
concept ImageArrayOrSingle =
    std::is_same_v<T, ImageArray> || std::is_same_v<T, ImageSingle>;

enum ImagePixelType { COLOR, DEPTH, DEPTH_STENCIL };

template <ImagePixelType ptype> struct ImageAspectVal {};

template <> struct ImageAspectVal<COLOR> {
  static constexpr const VkImageAspectFlags value = VK_IMAGE_ASPECT_COLOR_BIT;
};

template <> struct ImageAspectVal<DEPTH> {
  static constexpr const VkImageAspectFlags value = VK_IMAGE_ASPECT_DEPTH_BIT;
};

template <> struct ImageAspectVal<DEPTH_STENCIL> {
  static constexpr const VkImageAspectFlags value =
      VK_IMAGE_ASPECT_STENCIL_BIT | VK_IMAGE_ASPECT_DEPTH_BIT;
};

enum ImageType { I1D, I2D, I3D, ICUBE };

template <ImageType itype> struct ImageTypeVal {};

template <> struct ImageTypeVal<I1D> {
  static constexpr const VkImageType value = VK_IMAGE_TYPE_1D;
};

template <> struct ImageTypeVal<I2D> {
  static constexpr const VkImageType value = VK_IMAGE_TYPE_2D;
};

template <> struct ImageTypeVal<I3D> {
  static constexpr const VkImageType value = VK_IMAGE_TYPE_3D;
};

enum ImageViewType {
  V1D,
  V1DA,
  V2D,
  V2DA,
  VCUBE,
  VCUBEA,
  V3D,
};

template <ImageType itype, ImageViewType vtype> struct CompatibleViewType {
  constexpr static const bool value = false;
};

template <> struct CompatibleViewType<I1D, V1D> {
  constexpr static const bool value = true;
};

template <> struct CompatibleViewType<I1D, V1DA> {
  constexpr static const bool value = true;
};

template <> struct CompatibleViewType<I2D, V2D> {
  constexpr static const bool value = true;
};

template <> struct CompatibleViewType<I2D, V2DA> {
  constexpr static const bool value = true;
};

template <> struct CompatibleViewType<I3D, V3D> {
  constexpr static const bool value = true;
};
template <ImageType itype, ImageViewType vtype>
concept CompatibleViewTypeC = CompatibleViewType<itype, vtype>::value;

template <ImageViewType vtype> struct ImageViewTypeVal {};

template <> struct ImageViewTypeVal<V1D> {
  static constexpr const VkImageViewType value = VK_IMAGE_VIEW_TYPE_1D;
};

template <> struct ImageViewTypeVal<V1DA> {
  static constexpr const VkImageViewType value = VK_IMAGE_VIEW_TYPE_1D_ARRAY;
};

template <> struct ImageViewTypeVal<V2D> {
  static constexpr const VkImageViewType value = VK_IMAGE_VIEW_TYPE_2D;
};

template <> struct ImageViewTypeVal<V2DA> {
  static constexpr const VkImageViewType value = VK_IMAGE_VIEW_TYPE_2D_ARRAY;
};

template <> struct ImageViewTypeVal<VCUBE> {
  static constexpr const VkImageViewType value = VK_IMAGE_VIEW_TYPE_CUBE;
};
template <> struct ImageViewTypeVal<VCUBEA> {
  static constexpr const VkImageViewType value = VK_IMAGE_VIEW_TYPE_CUBE_ARRAY;
};
template <> struct ImageViewTypeVal<V3D> {
  static constexpr const VkImageViewType value = VK_IMAGE_VIEW_TYPE_3D;
};

template <ImagePixelType ptype> class ImageIPT : virtual public ImageInterface {
public:
  ImageIPT(ImageIPT &&another) noexcept : ImageInterface(std::move(another)) {}
  ImageIPT &operator=(ImageIPT &&another) noexcept {
    ImageInterface::operator=(std::move(another));
    return *this;
  }

protected:
  ImageIPT(VkFormat format) noexcept(ExceptionsDisabled) {
    if (format == VK_FORMAT_UNDEFINED || format == VK_FORMAT_MAX_ENUM)
      postError(LogicError("Image format must be defined"));
    m_createInfo.format = format;
  }
};

template <> class ImageIPT<COLOR> : virtual public ImageInterface {
public:
  unsigned redBits() const noexcept {
    return __detail::m_FormatRedBits(m_createInfo.format);
  }
  unsigned greenBits() const noexcept {
    return __detail::m_FormatGreenBits(m_createInfo.format);
  }
  unsigned blueBits() const noexcept {
    return __detail::m_FormatBlueBits(m_createInfo.format);
  }
  unsigned alphaBits() const noexcept {
    return __detail::m_FormatAlphaBits(m_createInfo.format);
  }

protected:
  ImageIPT(VkFormat format) noexcept(ExceptionsDisabled) {
    if (format == VK_FORMAT_UNDEFINED || format == VK_FORMAT_MAX_ENUM)
      postError(LogicError("Image format must be defined"));
    if (ImageInterface::isDepthFormat(format))
      postError(LogicError("Color image requires a color format"));
    m_createInfo.format = format;
  }
};

template <> class ImageIPT<DEPTH> : virtual public ImageInterface {
public:
  unsigned dBits() const noexcept {
    return __detail::m_FormatDepthBits(m_createInfo.format);
  }

protected:
  ImageIPT(VkFormat format) noexcept(ExceptionsDisabled) {
    if (format == VK_FORMAT_UNDEFINED || format == VK_FORMAT_MAX_ENUM)
      postError(LogicError("Image format must be defined"));
    if (!ImageInterface::isDepthFormat(format) || format == VK_FORMAT_S8_UINT)
      postError(LogicError("Depth image requires a depth format"));
    m_createInfo.format = format;
  }
};

template <> class ImageIPT<DEPTH_STENCIL> : virtual public ImageInterface {
public:
  unsigned dBits() const noexcept {
    return __detail::m_FormatDepthBits(m_createInfo.format);
  }
  unsigned sBits() const noexcept {
    return __detail::m_FormatStencilBits(m_createInfo.format);
  }

protected:
  ImageIPT(VkFormat format) noexcept(ExceptionsDisabled) {
    if (format == VK_FORMAT_UNDEFINED || format == VK_FORMAT_MAX_ENUM)
      postError(LogicError("Image format must be defined"));
    if (format != VK_FORMAT_D16_UNORM_S8_UINT &&
        format != VK_FORMAT_D24_UNORM_S8_UINT &&
        format != VK_FORMAT_D32_SFLOAT_S8_UINT)
      postError(LogicError("Depth/stencil image requires both aspects"));
    m_createInfo.format = format;
  }
};

template <ImageType itype> class ImageIT : virtual public ImageInterface {
public:
  ImageIT() noexcept { m_createInfo.imageType = ImageTypeVal<itype>::value; }
};

template <> class ImageIT<I1D> : virtual public ImageInterface {
public:
  ImageIT(unsigned width, unsigned height = 0,
          unsigned depth = 0) noexcept(ExceptionsDisabled) {
    if (!width || height > 1 || depth > 1)
      postError(
          LogicError("1D image requires nonzero width and unit height/depth"));
    m_createInfo.imageType = ImageTypeVal<I1D>::value;
    m_createInfo.extent.width = width;
    m_createInfo.extent.height = 1;
    m_createInfo.extent.depth = 1;
  }

  unsigned width() const noexcept { return m_createInfo.extent.width; }
};

template <> class ImageIT<I2D> : virtual public ImageInterface {
public:
  ImageIT(unsigned width, unsigned height,
          unsigned depth = 0) noexcept(ExceptionsDisabled) {
    if (!width || !height || depth > 1)
      postError(
          LogicError("2D image requires nonzero dimensions and unit depth"));
    m_createInfo.imageType = ImageTypeVal<I2D>::value;
    m_createInfo.extent.width = width;
    m_createInfo.extent.height = height;
    m_createInfo.extent.depth = 1;
  }

  unsigned width() const noexcept { return m_createInfo.extent.width; }

  unsigned height() const noexcept { return m_createInfo.extent.height; }
};

template <> class ImageIT<I3D> : virtual public ImageInterface {
public:
  ImageIT(unsigned width, unsigned height,
          unsigned depth) noexcept(ExceptionsDisabled) {
    if (!width || !height || !depth)
      postError(LogicError("3D image dimensions must be nonzero"));
    m_createInfo.imageType = ImageTypeVal<I3D>::value;
    m_createInfo.extent.width = width;
    m_createInfo.extent.height = height;
    m_createInfo.extent.depth = depth;
  }

  unsigned width() const noexcept { return m_createInfo.extent.width; }

  unsigned height() const noexcept { return m_createInfo.extent.height; }

  unsigned depth() const noexcept { return m_createInfo.extent.depth; }
};

template <ImagePixelType ptype, ImageType itype>
class ImageTypeInterface : public ImageIPT<ptype>, public ImageIT<itype> {
public:
  ImageTypeInterface(VkFormat format, unsigned width, unsigned height,
                     unsigned depth) noexcept(ExceptionsDisabled)
      : ImageIPT<ptype>(format), ImageIT<itype>(width, height, depth) {}
};

template <ImagePixelType ptype, ImageType itype, ImageArrayness iarr>
class BasicImage : public ImageTypeInterface<ptype, itype>,
                   public ImageArraynessT<iarr>::Type {
public:
  BasicImage(VkFormat format, unsigned width, unsigned height, unsigned depth,
             unsigned layers) noexcept(ExceptionsDisabled)
      : ImageTypeInterface<ptype, itype>(format, width, height, depth),
        ImageArraynessT<iarr>::Type(layers) {}
};

class ImageRestInterface : virtual public ImageInterface {
protected:
  ImageRestInterface(
      VkSampleCountFlagBits samples, uint32_t mipLevels,
      VkImageUsageFlags usage, VkImageCreateFlags flags,
      VkImageLayout initialLayout, VkImageTiling tiling,
      SharingInfo const &sharingInfo) noexcept(ExceptionsDisabled) {
    if (!mipLevels)
      postError(LogicError("Image mip level count must be nonzero"));
    m_createInfo.usage = usage;
    m_createInfo.flags = flags;
    m_createInfo.initialLayout = initialLayout;
    m_createInfo.samples = samples;
    m_createInfo.tiling = tiling;
    m_createInfo.mipLevels = mipLevels;
    m_createInfo.sharingMode = sharingInfo.sharingMode();
    m_createInfo.queueFamilyIndexCount = 0;
    m_createInfo.pQueueFamilyIndices = nullptr;
    if (sharingInfo.sharingMode() != VK_SHARING_MODE_EXCLUSIVE) {
      auto families = sharingInfo.queueFamilies();
      m_queueFamilies = std::make_shared<const std::vector<uint32_t>>(
          families.begin(), families.end());
      m_createInfo.queueFamilyIndexCount = m_queueFamilies->size();
      m_createInfo.pQueueFamilyIndices = m_queueFamilies->data();
    }
  }
};

} // namespace vkw
#endif // VKW_IMAGETYPES_HPP
