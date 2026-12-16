#include <gtest/gtest.h>
#include <vkw/Pipeline.hpp>
#include "DeviceFixture.hpp"
#include "MinimalShaders.hpp"
#include "DispatchOverride.hpp"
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
PFN_vkCreatePipelineLayout originalLayoutCreate;
std::vector<VkDescriptorSetLayout> capturedLayouts;
std::vector<VkPushConstantRange> capturedRanges;
VkPipelineLayoutCreateFlags capturedFlags;
VKAPI_ATTR VkResult VKAPI_CALL captureLayout(VkDevice device,
    const VkPipelineLayoutCreateInfo *info, const VkAllocationCallbacks *allocator, VkPipelineLayout *out) {
  capturedFlags = info->flags;
  capturedLayouts.assign(info->pSetLayouts, info->pSetLayouts + info->setLayoutCount);
  capturedRanges.assign(info->pPushConstantRanges, info->pPushConstantRanges + info->pushConstantRangeCount);
  auto copy = *info;
  // Capture an extension flag without requiring that device extension here.
  copy.flags = 0;
  return originalLayoutCreate(device, &copy, allocator, out);
}
TEST_F(PipelineInfoTest, ForwardsConfiguredLayoutAndOwnsCopiedAndMovedRanges) {
  vkw::DescriptorSetLayout descriptor(*device);
  const VkPushConstantRange range{VK_SHADER_STAGE_COMPUTE_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 16, 16};
  vkw::PipelineLayoutInfo configuration(descriptor, {&range, 1}, VK_PIPELINE_LAYOUT_CREATE_INDEPENDENT_SETS_BIT_EXT);
  auto copy = configuration;
  EXPECT_NE(copy.info().pPushConstantRanges, configuration.info().pPushConstantRanges);
  EXPECT_NE(copy.info().pSetLayouts, configuration.info().pSetLayouts);
  configuration = vkw::PipelineLayoutInfo{};
  auto moved = std::move(copy);
  copy = moved;
  moved = vkw::PipelineLayoutInfo{};
  configuration = std::move(copy);
  auto &core = const_cast<vkw::DeviceCore<1, 0> &>(device->core<1, 0>());
  originalLayoutCreate = core.vkCreatePipelineLayout;
  DispatchOverride capture(core.vkCreatePipelineLayout, &captureLayout);
  vkw::PipelineLayout layout(*device, configuration);
  ASSERT_EQ(capturedLayouts.size(), 1u);
  EXPECT_EQ(capturedLayouts[0], static_cast<VkDescriptorSetLayout>(descriptor));
  ASSERT_EQ(capturedRanges.size(), 1u);
  EXPECT_EQ(capturedRanges[0].stageFlags, range.stageFlags);
  EXPECT_EQ(capturedRanges[0].offset, 16u);
  EXPECT_EQ(capturedRanges[0].size, 16u);
  EXPECT_EQ(capturedFlags, VK_PIPELINE_LAYOUT_CREATE_INDEPENDENT_SETS_BIT_EXT);
  EXPECT_EQ(layout.info().pushConstantRangeCount, 1u);
}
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
TEST_F(PipelineInfoTest, SampleMasksOwnAndRefreshTheRequestedWords) {
  vkw::PipelineLayout layout(*device,vkw::PipelineLayoutInfo{});
  vkw::RenderingFormatInfo formats;vkw::GraphicsPipelineCreateInfo info(formats,layout);
  const VkGraphicsPipelineCreateInfo empty=info;EXPECT_EQ(empty.pMultisampleState->pSampleMask,nullptr);
  info.enableMultisampling(VK_SAMPLE_COUNT_64_BIT,false,false);
  VkSampleMask words[]={0x12345678,0x76543210};info.setSampleMask(words);
  auto check=[](const vkw::GraphicsPipelineCreateInfo &builder) {
    VkGraphicsPipelineCreateInfo raw=builder;
    EXPECT_EQ(raw.pViewportState->viewportCount,1u);EXPECT_EQ(raw.pViewportState->scissorCount,1u);
    ASSERT_NE(raw.pMultisampleState->pSampleMask,nullptr);
    EXPECT_EQ(raw.pMultisampleState->pSampleMask[0],0x12345678u);
    EXPECT_EQ(raw.pMultisampleState->pSampleMask[1],0x76543210u);
  };
  check(info);auto copy=info;
  EXPECT_NE(static_cast<VkGraphicsPipelineCreateInfo>(copy).pMultisampleState->pSampleMask,
    static_cast<VkGraphicsPipelineCreateInfo>(info).pMultisampleState->pSampleMask);
  info=vkw::GraphicsPipelineCreateInfo(formats,layout);check(copy);auto moved=std::move(copy);check(moved);
  copy=moved;check(copy);info=std::move(copy);check(info);
}
TEST_F(PipelineInfoTest, BlendSlotsFollowTheSubpassRatherThanAllColorImages) {
  vkw::RenderPassCreateInfoBuilder builder(1);
  auto add=[&] {return builder.addAttachment(VK_FORMAT_R8G8B8A8_UNORM,VK_SAMPLE_COUNT_1_BIT,
    VK_ATTACHMENT_LOAD_OP_DONT_CARE,VK_ATTACHMENT_STORE_OP_STORE,
    VK_ATTACHMENT_LOAD_OP_DONT_CARE,VK_ATTACHMENT_STORE_OP_DONT_CARE,
    VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);};
  auto used=add();add();builder.addSubpass().addColorAttachment(used,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
  vkw::RenderPass pass(*device,vkw::RenderPassCreateInfo(std::move(builder)));
  EXPECT_EQ(pass.subpassCount(),1u);EXPECT_EQ(pass.numColorAttachments(),1u);
  vkw::PipelineLayout layout(*device,vkw::PipelineLayoutInfo{});
  vkw::GraphicsPipelineCreateInfo info(pass,layout);const VkGraphicsPipelineCreateInfo raw=info;
  EXPECT_EQ(raw.subpass,0u);EXPECT_EQ(raw.pColorBlendState->attachmentCount,1u);
}
} // namespace
