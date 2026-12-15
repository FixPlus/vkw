#pragma once
#include <vkw/CommandRecorder.hpp>
#include <vkw/Queue.hpp>
#include "../fixtures/Shaders.hpp"
#include <array>
#include <optional>
#include <stdexcept>
#include <vector>

namespace vkw::workflows {
inline std::vector<uint32_t> compute(Device &device, uint32_t family,
    std::span<const uint32_t> input,
    std::optional<std::pair<uint32_t, uint32_t>> specialization = std::nullopt) {
  auto allocator = DeviceAllocator::createDefault(device);
  AllocationCreateInfo memory{
      .flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT,
      .usage = VMA_MEMORY_USAGE_AUTO_PREFER_HOST,
      .requiredFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT};
  Buffer<uint32_t> data(*allocator, input.size(), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, memory);
  std::copy(input.begin(), input.end(), data.mapped().begin());
  data.flush();
  std::array bindings{DescriptorSetLayoutBinding(0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_SHADER_STAGE_COMPUTE_BIT)};
  DescriptorSetLayout setLayout(device, bindings);
  PipelineLayout layout(device, setLayout);
  ComputeShader shader(device, SPIRVModule(fixtures::computeSpirv));
  ComputePipelineCreateInfo info(layout, shader, [&] {
    SpecializationConstants values;
    if (specialization) {
      values.addConstant(specialization->first, 0);
      values.addConstant(specialization->second, 1);
    }
    return values;
  }()); // The temporary owner is gone before pipeline creation.
  ComputePipeline pipeline(device, info);
  std::array<VkDescriptorPoolSize, 1> sizes{{{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1}}};
  DescriptorPool descriptors(device, 1, sizes, VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT);
  DescriptorSet set(descriptors, setLayout);
  DescriptorWrite write(0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER);
  write.addBuffer(data, 0, input.size_bytes());
  set.write(write);
  CommandPool pool(device, VK_COMMAND_POOL_CREATE_TRANSIENT_BIT, family);
  PrimaryCommandBuffer commands(pool);
  {
    BufferRecorder recording(commands, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);
    auto pass = recording.beginComputePass();
    VkBufferMemoryBarrier barrier{.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_HOST_WRITE_BIT,
        .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .buffer = data, .offset = 0, .size = VK_WHOLE_SIZE};
    pass.bufferMemoryBarrier(VK_PIPELINE_STAGE_HOST_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, {&barrier, 1});
    pass.bindPipeline(pipeline);
    pass.bindDescriptorSet(layout, VK_PIPELINE_BIND_POINT_COMPUTE, set, 0);
    pass.dispatch(static_cast<uint32_t>(input.size()), 1, 1);
    barrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    pass.bufferMemoryBarrier(VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_HOST_BIT, {&barrier, 1});
  }
  Queue queue(device, family, 0);
  Fence fence(device);
  SubmitInfo submission;
  submission.addCommands(commands);
  queue.submit(submission, fence);
  if (!fence.wait()) throw std::runtime_error("Compute fence timed out");
  data.invalidate();
  auto values = data.mapped();
  return {values.begin(), values.begin() + input.size()};
}
} // namespace vkw::workflows
