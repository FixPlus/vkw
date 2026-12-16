#include <gtest/gtest.h>

#include "../workflows/Compute.hpp"
#include "DeviceFixture.hpp"
#include "DispatchOverride.hpp"
#include <array>
#include <vector>
#include <vkw/CommandRecorder.hpp>

namespace {
using DynamicDescriptorTest = DeviceFixture;
std::vector<uint32_t> capturedOffsets;
std::vector<VkDescriptorSet> capturedSets;
uint32_t capturedFirstSet;
VKAPI_ATTR void VKAPI_CALL captureBind(VkCommandBuffer, VkPipelineBindPoint,
                                       VkPipelineLayout, uint32_t first,
                                       uint32_t count,
                                       const VkDescriptorSet *sets,
                                       uint32_t offsets,
                                       const uint32_t *values) {
  capturedFirstSet = first;
  capturedSets.assign(sets, sets + count);
  capturedOffsets.assign(values, values + offsets);
}
TEST_F(DynamicDescriptorTest,
       OrdersBindingsAndArrayElementsForBothBindHelpers) {
  const std::array bindings{vkw::DescriptorSetLayoutBinding(
                                4, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC,
                                VK_SHADER_STAGE_COMPUTE_BIT, 2),
                            vkw::DescriptorSetLayoutBinding(
                                1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC,
                                VK_SHADER_STAGE_COMPUTE_BIT)};
  vkw::DescriptorSetLayout first(*device, bindings);
  auto reversed = bindings;
  std::ranges::reverse(reversed);
  vkw::DescriptorSetLayout second(*device, reversed);
  const std::array sizes{
      VkDescriptorPoolSize{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC, 4},
      VkDescriptorPoolSize{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 2}};
  vkw::DescriptorPool pool(*device, 2, sizes,
                           VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT);
  vkw::DescriptorSet a(pool, first), b(pool, second);
  a.setDynamicOffset(4, 80, 1);
  a.setDynamicOffset(1, 16);
  a.setDynamicOffset(4, 64);
  b.setDynamicOffset(4, 160, 1);
  b.setDynamicOffset(4, 128);
  b.setDynamicOffset(1, 32);
  const std::array layouts{std::cref(first), std::cref(second)};
  vkw::PipelineLayout layout(*device, layouts);
  vkw::CommandPool commandPool(*device, 0, familyIndex);
  vkw::PrimaryCommandBuffer commands(commandPool);
  auto &core = const_cast<vkw::DeviceCore<1, 0> &>(device->core<1, 0>());
  DispatchOverride hook(core.vkCmdBindDescriptorSets, &captureBind);
  vkw::DescriptorRecorder recorder(commands);
  recorder.bindDescriptorSet(layout, VK_PIPELINE_BIND_POINT_COMPUTE, a, 1);
  EXPECT_EQ(capturedFirstSet, 1u);
  EXPECT_EQ(capturedSets, (std::vector<VkDescriptorSet>{a}));
  EXPECT_EQ(capturedOffsets, (std::vector<uint32_t>{16, 64, 80}));
  const std::array sets{std::cref(a), std::cref(b)};
  recorder.bindDescriptorSets(layout, VK_PIPELINE_BIND_POINT_COMPUTE, sets, 0);
  EXPECT_EQ(capturedFirstSet, 0u);
  EXPECT_EQ(capturedSets, (std::vector<VkDescriptorSet>{a, b}));
  EXPECT_EQ(capturedOffsets, (std::vector<uint32_t>{16, 64, 80, 32, 128, 160}));
}
TEST_F(DynamicDescriptorTest, ExecutesDistinctAlignedStorageBufferRegions) {
  // Use the canonical shader at binding zero; each dispatch selects an
  // independently aligned descriptor window of the same backing allocation.
  const auto alignment = device->physicalDevice()
                             .properties()
                             .limits.minStorageBufferOffsetAlignment;
  const uint32_t stride =
      static_cast<uint32_t>(std::max<VkDeviceSize>(4, alignment) / 4);
  auto allocator = vkw::DeviceAllocator::createDefault(*device);
  vkw::AllocationCreateInfo host{
      .flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT |
               VMA_ALLOCATION_CREATE_MAPPED_BIT,
      .usage = VMA_MEMORY_USAGE_AUTO_PREFER_HOST,
      .requiredFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT};
  vkw::Buffer<uint32_t> data(*allocator, stride * 3,
                             VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, host);
  std::fill(data.mapped().begin(), data.mapped().end(), 0u);
  data.mapped()[0] = 5;
  data.mapped()[stride] = 11;
  data.mapped()[2 * stride] = 19;
  data.flush();
  const std::array bindings{vkw::DescriptorSetLayoutBinding(
      0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC,
      VK_SHADER_STAGE_COMPUTE_BIT)};
  vkw::DescriptorSetLayout setLayout(*device, bindings);
  vkw::PipelineLayout layout(*device, setLayout);
  vkw::ComputeShader shader(*device,
                            vkw::SPIRVModule(vkw::fixtures::computeSpirv));
  vkw::ComputePipeline pipeline(*device,
                                vkw::ComputePipelineCreateInfo(layout, shader));
  const VkDescriptorPoolSize size{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC, 1};
  vkw::DescriptorPool pool(*device, 1, {&size, 1},
                           VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT);
  vkw::DescriptorSet set(pool, setLayout);
  vkw::DescriptorWrite write(0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC);
  write.addBuffer(data, 0, 4);
  set.write(write);
  vkw::CommandPool commandPool(*device, 0, familyIndex);
  vkw::PrimaryCommandBuffer commands(commandPool);
  {
    vkw::BufferRecorder recording(commands,
                                  VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);
    auto pass = recording.beginComputePass();
    VkMemoryBarrier barrier{.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
                            .srcAccessMask = VK_ACCESS_HOST_WRITE_BIT,
                            .dstAccessMask = VK_ACCESS_SHADER_READ_BIT |
                                             VK_ACCESS_SHADER_WRITE_BIT};
    pass.memoryBarrier(VK_PIPELINE_STAGE_HOST_BIT,
                       VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, {&barrier, 1});
    pass.bindPipeline(pipeline);
    for (uint32_t region : {1u, 2u}) {
      set.setDynamicOffset(0, region * stride * 4);
      if (region == 1)
        pass.bindDescriptorSet(layout, VK_PIPELINE_BIND_POINT_COMPUTE, set, 0);
      else {
        std::array sets{std::cref(set)};
        pass.bindDescriptorSets(layout, VK_PIPELINE_BIND_POINT_COMPUTE, sets,
                                0);
      }
      pass.dispatch(1, 1, 1);
    }
    barrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    pass.memoryBarrier(VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                       VK_PIPELINE_STAGE_HOST_BIT, {&barrier, 1});
  }
  vkw::Queue queue(*device, familyIndex, 0);
  vkw::Fence fence(*device);
  vkw::SubmitInfo submission;
  submission.addCommands(commands);
  queue.submit(submission, fence);
  ASSERT_TRUE(fence.wait());
  data.invalidate();
  EXPECT_EQ(data.mapped()[0], 5u);
  EXPECT_EQ(data.mapped()[stride], 11u * 3 + 7);
  EXPECT_EQ(data.mapped()[2 * stride], 19u * 3 + 7);
}
} // namespace
