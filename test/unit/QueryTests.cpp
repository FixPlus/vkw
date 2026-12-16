#include <gtest/gtest.h>

#include "../workflows/Render.hpp"
#include "DeviceFixture.hpp"
#include "RenderTarget.hpp"
#include <array>
#include <vkw/CommandRecorder.hpp>
#include <vkw/Queue.hpp>

namespace {
using QueryTest = DeviceFixture;
TEST_F(QueryTest, OcclusionCountsRasterizedSamplesInBothWidths) {
  std::array<uint64_t, 2> samples{};
  auto pixels =
      vkw::workflows::render(*device, familyIndex, false, false, &samples);
  ASSERT_EQ(pixels.size(), 8u * 8u * 4u);
  EXPECT_GT(samples[0], 0u);
  EXPECT_EQ(samples[0], samples[1]);
}
TEST_F(QueryTest, OcclusionReturnsCompletedZeroSamplesInBothWidths) {
  auto allocator = vkw::DeviceAllocator::createDefault(*device);
  RenderTarget target(*device, *allocator);
  vkw::OcclusionQuery queries(*device, 1);
  vkw::CommandPool pool(*device, 0, familyIndex);
  vkw::PrimaryCommandBuffer commands(pool);
  {
    vkw::BufferRecorder recording(commands,
                                  VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);
    {
      auto transfer = recording.beginTransferPass();
      transfer.resetQuery(queries);
    }
    VkClearValue clear{};
    auto pass = recording.beginRenderPass(
        target.frame, target.frame.getFullRenderArea(), false, {&clear, 1});
    pass.beginQuery(queries, 0, 0);
    pass.endQuery(queries, 0);
  }
  vkw::Queue queue(*device, familyIndex, 0);
  vkw::Fence fence(*device);
  vkw::SubmitInfo submission;
  submission.addCommands(commands);
  queue.submit(submission, fence);
  ASSERT_TRUE(fence.wait());
  std::array<uint32_t, 1> narrow{0xdeadbeefu};
  std::array<uint64_t, 1> wide{0xdeadbeefdeadbeefULL};
  queries.getResults(narrow);
  queries.getResults(wide);
  EXPECT_EQ(narrow[0], 0u);
  EXPECT_EQ(wide[0], 0u);
}
} // namespace
