#include <gtest/gtest.h>
#include "../workflows/Render.hpp"
#include "DeviceFixture.hpp"

namespace {
void inspectPixels(const std::vector<uint8_t> &pixels) {
  ASSERT_EQ(pixels.size(), vkw::workflows::renderWidth * vkw::workflows::renderHeight * 4);
  auto pixel = [&](unsigned x, unsigned y) {
    auto i = (y * vkw::workflows::renderWidth + x) * 4;
    return std::array{pixels[i], pixels[i+1], pixels[i+2], pixels[i+3]};
  };
  // Samples are far from triangle edges. Exact RGBA8 UNORM constants need no tolerance.
  EXPECT_EQ(pixel(4,3), (std::array<uint8_t,4>{255,0,0,255}));
  EXPECT_EQ(pixel(0,0), (std::array<uint8_t,4>{0,0,0,255}));
}
using RenderTest = DeviceFixture;
TEST_F(RenderTest, DefaultDrawAndIndexedDrawRenderAndOccludeWithDepth) {
  inspectPixels(vkw::workflows::render(*device, familyIndex));
  inspectPixels(vkw::workflows::render(*device, familyIndex, true));
}
class DynamicRenderTest : public DeviceFixture {
public:
  DynamicRenderTest() : DeviceFixture({1,3,0}, true) {}
};
TEST_F(DynamicRenderTest, RendersColorAndDepthThroughVulkan13) {
  inspectPixels(vkw::workflows::render(*device, familyIndex, false, true));
}
TEST(RenderingFormatTest, RebuildsOwnedFormatPointersAndInitializesStructureType) {
  auto make = [] {
    vkw::RenderingFormatInfo formats;
    formats.addColorAttachment(VK_FORMAT_R8G8B8A8_UNORM, false).addDepthAttachment(VK_FORMAT_D32_SFLOAT);
    return formats;
  };
  auto inspect = [](const vkw::RenderingFormatInfo &formats) {
    auto &view = formats.get();
    EXPECT_EQ(view.sType, VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO);
    ASSERT_EQ(view.colorAttachmentCount, 1u);
    EXPECT_EQ(view.pColorAttachmentFormats[0], VK_FORMAT_R8G8B8A8_UNORM);
    EXPECT_EQ(view.depthAttachmentFormat, VK_FORMAT_D32_SFLOAT);
    EXPECT_EQ(view.viewMask, 0u);
  };
  auto original = make(); inspect(original);
  auto copy = original; inspect(copy);
  auto moved = std::move(copy); inspect(moved);
  copy = original; inspect(copy);
  copy = make(); inspect(copy);
  moved = std::move(copy); inspect(moved);
}
} // namespace
