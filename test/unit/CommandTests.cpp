#include <gtest/gtest.h>
#include <vkw/CommandRecorder.hpp>
#include <vkw/Queue.hpp>
#include "DeviceFixture.hpp"
#include "DispatchOverride.hpp"
#include "RenderTarget.hpp"
#include <array>

namespace {
using CommandTest = DeviceFixture;
std::vector<VkCommandBufferLevel> levels;
PFN_vkAllocateCommandBuffers allocateOriginal;
VKAPI_ATTR VkResult VKAPI_CALL captureAllocate(VkDevice device, const VkCommandBufferAllocateInfo *info, VkCommandBuffer *out) {
  levels.push_back(info->level);
  return allocateOriginal(device, info, out);
}
std::vector<std::array<int64_t, 5>> draws;
VKAPI_ATTR void VKAPI_CALL captureDraw(VkCommandBuffer, uint32_t count, uint32_t instances, uint32_t first, uint32_t firstInstance) {
  draws.push_back({count, instances, first, 0, firstInstance});
}
VKAPI_ATTR void VKAPI_CALL captureIndexed(VkCommandBuffer, uint32_t count, uint32_t instances, uint32_t first, int32_t offset, uint32_t firstInstance) {
  draws.push_back({count, instances, first, offset, firstInstance});
}
TEST_F(CommandTest, ForwardsLevelsAndExactDrawDefaults) {
  auto &core = const_cast<vkw::DeviceCore<1, 0> &>(device->core<1, 0>());
  vkw::CommandPool pool(*device, VK_COMMAND_POOL_CREATE_TRANSIENT_BIT, familyIndex);
  levels.clear();
  allocateOriginal = core.vkAllocateCommandBuffers;
  DispatchOverride allocation(core.vkAllocateCommandBuffers, &captureAllocate);
  vkw::PrimaryCommandBuffer primary(pool);
  vkw::SecondaryCommandBuffer secondary(pool);
  EXPECT_EQ(levels, (std::vector<VkCommandBufferLevel>{VK_COMMAND_BUFFER_LEVEL_PRIMARY, VK_COMMAND_BUFFER_LEVEL_SECONDARY}));
  auto allocator = vkw::DeviceAllocator::createDefault(*device);
  RenderTarget target(*device, *allocator);
  draws.clear();
  DispatchOverride draw(core.vkCmdDraw, &captureDraw);
  DispatchOverride indexed(core.vkCmdDrawIndexed, &captureIndexed);
  {
    vkw::RenderPassRecorder recorder(secondary, target.frame);
    recorder.draw(3);
    recorder.draw(4, 0);
    recorder.draw(5, 6, 7, 8);
    recorder.drawIndexed(9);
    recorder.drawIndexed(10, 0);
    recorder.drawIndexed(11, 12, 13, -14, 15);
  }
  EXPECT_EQ(draws, (std::vector<std::array<int64_t, 5>>{
      {3,1,0,0,0}, {4,0,0,0,0}, {5,6,7,0,8},
      {9,1,0,0,0}, {10,0,0,0,0}, {11,12,13,-14,15}}));
}
TEST_F(CommandTest, ExecutesSecondaryWithinInheritedRenderPass) {
  auto allocator = vkw::DeviceAllocator::createDefault(*device);
  RenderTarget target(*device, *allocator);
  vkw::CommandPool pool(*device, VK_COMMAND_POOL_CREATE_TRANSIENT_BIT, familyIndex);
  vkw::PrimaryCommandBuffer primary(pool);
  vkw::SecondaryCommandBuffer secondary(pool);
  { vkw::RenderPassRecorder recorder(secondary, target.frame); }
  {
    vkw::BufferRecorder recording(primary, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);
    VkClearValue clear{};
    auto pass = recording.beginRenderPass(target.frame, target.frame.getFullRenderArea(), true, {&clear, 1});
    std::array commands{std::cref(secondary)};
    pass.executeCommands(commands);
  }
  vkw::Queue queue(*device, familyIndex, 0);
  vkw::Fence fence(*device);
  vkw::SubmitInfo submission;
  submission.addCommands(primary);
  queue.submit(submission, fence);
  EXPECT_TRUE(fence.wait());
}
} // namespace
