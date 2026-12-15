#include "DeviceFixture.hpp"
#include <cstdio>
#include <cstdlib>
#include <gtest/gtest.h>
#include <vkw/Image.hpp>

namespace {
template <vkw::ImagePixelType P = vkw::COLOR>
struct Metadata : vkw::BasicImage<P, vkw::I2D, vkw::SINGLE>,
                  vkw::ImageRestInterface {
  Metadata(const vkw::SharingInfo &sharing,
           VkFormat format = VK_FORMAT_R8G8B8A8_UNORM)
      : vkw::BasicImage<P, vkw::I2D, vkw::SINGLE>(format, 4, 4, 1, 1),
        vkw::ImageRestInterface(
            VK_SAMPLE_COUNT_1_BIT, 1, VK_IMAGE_USAGE_TRANSFER_SRC_BIT, 0,
            VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_TILING_OPTIMAL, sharing) {}
  operator VkImage() const noexcept override { return VK_NULL_HANDLE; }
};
static_assert(vkw::ImageArrayOrSingle<vkw::ImageArray>);
static_assert(vkw::ImageArrayOrSingle<vkw::ImageSingle>);
static_assert(!vkw::ImageArrayOrSingle<int>);
static_assert(!std::is_copy_constructible_v<vkw::Image<vkw::COLOR, vkw::I2D>>);
static_assert(std::is_move_constructible_v<vkw::Image<vkw::COLOR, vkw::I2D>>);
static_assert(std::is_same_v<vkw::NonOwningImage, vkw::NonOwingImage>);
TEST(ImageMetadataTest,
     QueueFamiliesOutliveConfigurationAndRepeatedVirtualBaseMoves) {
  auto make = [] {
    vkw::SharingInfo sharing;
    sharing.addQueueFamily(2).addQueueFamily(7);
    return Metadata<>(sharing);
  };
  auto source = make();
  auto copy = source;
  auto moved = std::move(copy);
  source = Metadata<>(vkw::SharingInfo{});
  auto inspect = [](const auto &image) {
    const auto &info = image.fullInfo();
    EXPECT_EQ(info.sharingMode, VK_SHARING_MODE_CONCURRENT);
    ASSERT_EQ(info.queueFamilyIndexCount, 2u);
    EXPECT_EQ(info.pQueueFamilyIndices[0], 2u);
    EXPECT_EQ(info.pQueueFamilyIndices[1], 7u);
  };
  inspect(moved);
  source = std::move(moved);
  inspect(source);
  copy = source;
  inspect(copy);
  EXPECT_EQ(source.completeSubresourceRange().aspectMask,
            VK_IMAGE_ASPECT_COLOR_BIT);
}
TEST(ImageMetadataTest, CompleteRangesPreserveDepthAndStencilAspects) {
  Metadata<vkw::DEPTH> depth({}, VK_FORMAT_D32_SFLOAT);
  Metadata<vkw::DEPTH_STENCIL> both({}, VK_FORMAT_D24_UNORM_S8_UINT);
  EXPECT_EQ(depth.completeSubresourceRange().aspectMask,
            VK_IMAGE_ASPECT_DEPTH_BIT);
  EXPECT_EQ(both.completeSubresourceRange().aspectMask,
            VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT);
}
using ImageTest = DeviceFixture;
using ColorImage = vkw::Image<vkw::COLOR, vkw::I2D>;
using ColorView = vkw::ImageView<vkw::COLOR, vkw::V2D>;
TEST_F(ImageTest, AllocationsAndViewsMoveWithoutLosingTheirOwners) {
  auto allocator = vkw::DeviceAllocator::createDefault(*device);
  auto make = [&] {
    return ColorImage(
        *allocator, {.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE},
        VK_FORMAT_R8G8B8A8_UNORM, 4, 4, 1, 1, 1, VK_IMAGE_USAGE_SAMPLED_BIT);
  };
  auto image = make();
  auto handle = static_cast<VkImage>(image);
  auto moved = std::move(image);
  EXPECT_EQ(static_cast<VkImage>(moved), handle);
  image = std::move(moved);
  EXPECT_EQ(static_cast<VkImage>(image), handle);
  ColorView view(*device, image, image.format());
  auto viewHandle = static_cast<VkImageView>(view);
  auto movedView = std::move(view);
  EXPECT_EQ(static_cast<VkImageView>(movedView), viewHandle);
  view = std::move(movedView);
  EXPECT_EQ(static_cast<VkImageView>(view), viewHandle);
}
#ifdef VKW_ENABLE_REFERENCE_GUARD
void fatalImage(const vkw::Error &error) {
  std::fprintf(stderr, "%s", error.what());
  std::fflush(stderr);
  std::_Exit(83);
}
TEST_F(ImageTest, ViewDiagnosesPrematureImageDestruction) {
  auto style = ::testing::FLAGS_gtest_death_test_style;
  ::testing::FLAGS_gtest_death_test_style = "threadsafe";
  EXPECT_EXIT(
      {
        vkw::addIrrecoverableErrorCallback(fatalImage);
        auto allocator = vkw::DeviceAllocator::createDefault(*device);
        auto image = std::make_unique<ColorImage>(
            *allocator,
            vkw::AllocationCreateInfo{.usage =
                                          VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE},
            VK_FORMAT_R8G8B8A8_UNORM, 4, 4, 1, 1, 1,
            VK_IMAGE_USAGE_SAMPLED_BIT);
        ColorView view(*device, *image, image->format());
        auto movedView = std::move(view);
        view = std::move(movedView);
        image.reset();
      },
      ::testing::ExitedWithCode(83), "Number of strong references left: 1");
  ::testing::FLAGS_gtest_death_test_style = style;
}
#endif
} // namespace
