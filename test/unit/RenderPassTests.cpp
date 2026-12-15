#include <gtest/gtest.h>
#include <vkw/RenderPass.hpp>
#include "DeviceFixture.hpp"

namespace {
vkw::RenderPassCreateInfo depthInfo(unsigned subpasses) {
  vkw::RenderPassCreateInfoBuilder builder(subpasses);
  auto depth = builder.addAttachment(VK_FORMAT_D32_SFLOAT, VK_SAMPLE_COUNT_1_BIT,
      VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_STORE,
      VK_ATTACHMENT_LOAD_OP_DONT_CARE, VK_ATTACHMENT_STORE_OP_DONT_CARE,
      VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
  builder.addSubpass().addDepthAttachment(depth, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
  for (unsigned i = 1; i < subpasses; ++i) builder.addSubpass();
  return vkw::RenderPassCreateInfo(std::move(builder));
}
void inspect(const vkw::RenderPassCreateInfo &info) {
  for (int i = 0; i < 3; ++i) {
    auto raw = info.get();
    ASSERT_EQ(raw.subpassCount, 3u);
    ASSERT_NE(raw.pSubpasses[0].pDepthStencilAttachment, nullptr);
    EXPECT_EQ(raw.pSubpasses[0].pDepthStencilAttachment->attachment, 0u);
    EXPECT_EQ(raw.pSubpasses[0].pDepthStencilAttachment->layout,
              VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
    EXPECT_EQ(raw.pSubpasses[1].pDepthStencilAttachment, nullptr);
    EXPECT_EQ(raw.pSubpasses[2].pDepthStencilAttachment, nullptr);
  }
}
TEST(RenderPassInfoTest, OwnsDepthAcrossRepeatedViewsCopiesAndMoves) {
  auto original = depthInfo(3);
  inspect(original);
  auto copy = original;
  inspect(copy);
  auto moved = std::move(copy);
  inspect(moved);
  copy = original;
  inspect(copy);
  copy = std::move(moved);
  inspect(copy);
  // Destroy a source before rebuilding the destination's view.
  auto detached = [] { auto source = depthInfo(3); (void)source.get(); return source; }();
  inspect(detached);
}
using RenderPassTest = DeviceFixture;
TEST_F(RenderPassTest, CreatesDepthPassOnSelectedDriver) {
  auto info = depthInfo(1);
  vkw::RenderPass pass(*device, info);
  EXPECT_NE(static_cast<VkRenderPass>(pass), VK_NULL_HANDLE);
}
} // namespace
