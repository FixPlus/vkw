#pragma once
#include <vkw/CommandRecorder.hpp>
#include <vkw/Queue.hpp>
#include <vkw/StagingBuffer.hpp>
#include <stdexcept>
#include <vector>

namespace vkw::workflows {
inline std::vector<uint32_t> transferBuffer(Device &device, uint32_t family,
                                          std::span<const uint32_t> pattern) {
  auto allocator = DeviceAllocator::createDefault(device);
  StagingBuffer<uint32_t> upload(*allocator, pattern);
  upload.flush();
  AllocationCreateInfo localInfo{.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};
  Buffer<uint32_t> local(*allocator, pattern.size(),
      VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT, localInfo);
  AllocationCreateInfo hostInfo{
      .flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT,
      .usage = VMA_MEMORY_USAGE_AUTO_PREFER_HOST,
      .requiredFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT};
  Buffer<uint32_t> readback(*allocator, pattern.size(), VK_BUFFER_USAGE_TRANSFER_DST_BIT, hostInfo);
  CommandPool pool(device, VK_COMMAND_POOL_CREATE_TRANSIENT_BIT, family);
  PrimaryCommandBuffer commands(pool);
  {
    BufferRecorder recording(commands, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);
    auto transfer = recording.beginTransferPass();
    VkBufferMemoryBarrier barrier{.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_HOST_WRITE_BIT, .dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .buffer = upload, .offset = 0, .size = VK_WHOLE_SIZE};
    transfer.bufferMemoryBarrier(VK_PIPELINE_STAGE_HOST_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, {&barrier, 1});
    VkBufferCopy copy{0, 0, pattern.size_bytes()};
    transfer.copyBufferToBuffer(upload, local, {&copy, 1});
    barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    barrier.buffer = local;
    transfer.bufferMemoryBarrier(VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, {&barrier, 1});
    transfer.copyBufferToBuffer(local, readback, {&copy, 1});
    barrier.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    barrier.buffer = readback;
    transfer.bufferMemoryBarrier(VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT, {&barrier, 1});
  }
  Queue queue(device, family, 0);
  Fence fence(device);
  SubmitInfo submission;
  submission.addCommands(commands);
  queue.submit(submission, fence);
  if (!fence.wait()) throw std::runtime_error("Buffer transfer fence timed out");
  readback.invalidate();
  auto values = readback.mapped();
  return {values.begin(), values.begin() + pattern.size()};
}
} // namespace vkw::workflows
