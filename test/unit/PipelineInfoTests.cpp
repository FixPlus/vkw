#include <gtest/gtest.h>
#include <vkw/Pipeline.hpp>
#include "DeviceFixture.hpp"
#include "MinimalShaders.hpp"
#include <cstring>

namespace {
vkw::SpecializationConstants constants() {
  vkw::SpecializationConstants values;
  values.addConstant(uint32_t{0x1234abcd}, 7);
  values.addConstant(float{3.5f}, 19);
  return values;
}
void inspect(const VkSpecializationInfo *info) {
  ASSERT_NE(info, nullptr);
  ASSERT_EQ(info->mapEntryCount, 2u);
  ASSERT_EQ(info->dataSize, 8u);
  EXPECT_EQ(info->pMapEntries[0].constantID, 7u);
  EXPECT_EQ(info->pMapEntries[0].offset, 0u);
  EXPECT_EQ(info->pMapEntries[0].size, sizeof(uint32_t));
  EXPECT_EQ(info->pMapEntries[1].constantID, 19u);
  EXPECT_EQ(info->pMapEntries[1].offset, 4u);
  EXPECT_EQ(info->pMapEntries[1].size, sizeof(float));
  uint32_t first = 0;
  float second = 0;
  std::memcpy(&first, info->pData, sizeof(first));
  std::memcpy(&second, static_cast<const char *>(info->pData) + 4, sizeof(second));
  EXPECT_EQ(first, 0x1234abcdu);
  EXPECT_EQ(second, 3.5f);
}
using PipelineInfoTest = DeviceFixture;
TEST_F(PipelineInfoTest, ComputeOwnsTemporaryConstantsAcrossCopiesAndMoves) {
  vkw::PipelineLayout layout(*device, vkw::PipelineLayoutInfo{});
  vkw::ComputeShader shader(*device, minimalShader(VK_SHADER_STAGE_COMPUTE_BIT));
  vkw::ComputePipelineCreateInfo empty(layout, shader);
  EXPECT_EQ(static_cast<VkComputePipelineCreateInfo>(empty).stage.pSpecializationInfo, nullptr);
  auto info = [&] { return vkw::ComputePipelineCreateInfo(layout, shader, constants()); }();
  for (int i = 0; i < 3; ++i) inspect(static_cast<VkComputePipelineCreateInfo>(info).stage.pSpecializationInfo);
  auto copy = info;
  info = empty;
  inspect(static_cast<VkComputePipelineCreateInfo>(copy).stage.pSpecializationInfo);
  auto moved = std::move(copy);
  inspect(static_cast<VkComputePipelineCreateInfo>(moved).stage.pSpecializationInfo);
  empty = std::move(moved);
  inspect(static_cast<VkComputePipelineCreateInfo>(empty).stage.pSpecializationInfo);
  copy = empty;
  inspect(static_cast<VkComputePipelineCreateInfo>(copy).stage.pSpecializationInfo);
}
TEST_F(PipelineInfoTest, GraphicsOwnsTemporaryConstantsAndClearsReplacement) {
  vkw::PipelineLayout layout(*device, vkw::PipelineLayoutInfo{});
  vkw::VertexShader shader(*device, minimalShader(VK_SHADER_STAGE_VERTEX_BIT));
  vkw::RenderingFormatInfo formats;
  vkw::GraphicsPipelineCreateInfo info(formats, layout);
  info.addShader(shader, constants());
  auto check = [](const vkw::GraphicsPipelineCreateInfo &builder) {
    auto raw = static_cast<VkGraphicsPipelineCreateInfo>(builder);
    ASSERT_EQ(raw.stageCount, 1u);
    inspect(raw.pStages[0].pSpecializationInfo);
  };
  check(info);
  auto copy = info;
  info.clearShaders();
  check(copy);
  auto moved = std::move(copy);
  check(moved);
  info = moved;
  check(info);
  copy = std::move(info);
  check(copy);
  copy.addShader(shader);
  auto raw = static_cast<VkGraphicsPipelineCreateInfo>(copy);
  ASSERT_EQ(raw.stageCount, 1u);
  EXPECT_EQ(raw.pStages[0].pSpecializationInfo, nullptr);
}
TEST_F(PipelineInfoTest, RetainsLayoutsFromValueSpansAndBuilderRanges) {
  vkw::DescriptorSetLayout descriptor(*device);
  std::span<const vkw::DescriptorSetLayout> descriptors(&descriptor, 1);
  vkw::PipelineLayoutInfo info(descriptors);
  ASSERT_EQ(info.info().setLayoutCount, 1u);
  EXPECT_EQ(info.info().pSetLayouts[0], static_cast<VkDescriptorSetLayout>(descriptor));
  EXPECT_EQ(std::distance(info.begin(), info.end()), 1);
  const auto &constant = info;
  EXPECT_EQ(std::distance(constant.begin(), constant.end()), 1);
  vkw::PipelineLayout layout(*device, info);
  ASSERT_EQ(layout.info().setLayoutCount, 1u);
  EXPECT_EQ(layout.info().pSetLayouts[0], static_cast<VkDescriptorSetLayout>(descriptor));
}
} // namespace
