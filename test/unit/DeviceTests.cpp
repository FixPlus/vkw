#include <gtest/gtest.h>
#include <vkw/CommandBuffer.hpp>

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <utility>

namespace {
// Declare before the buffer so the bound buffer is destroyed before its memory.
struct DeviceMemory {
  const vkw::Device &device;
  VkDeviceMemory handle = VK_NULL_HANDLE;
  void *mapped = nullptr;

  ~DeviceMemory() {
    const auto &core = device.core<1, 0>();
    if (mapped)
      core.vkUnmapMemory(device, handle);
    if (handle)
      core.vkFreeMemory(device, handle, vkw::HostAllocator::get());
  }
};
} // namespace

TEST(DeviceTest, SubmitsBufferFillAndReadsBack) {
  const vkw::Library library;
  const vkw::Instance instance(library, {});
  auto devices = vkw::PhysicalDevice::enumerate(instance);
  ASSERT_FALSE(devices.empty()) << "No Vulkan ICD/device is available";

#ifdef VKW_TEST_EXPECT_SWIFTSHADER
  // Fail if driver selection accidentally falls back to the host GPU.
  ASSERT_EQ(devices.size(), 1u);
  ASSERT_EQ(devices.front().properties().deviceType,
            VK_PHYSICAL_DEVICE_TYPE_CPU);
  ASSERT_NE(std::string_view(devices.front().properties().deviceName)
                .find("SwiftShader"), std::string_view::npos);
#endif

  auto physicalDevice = std::move(devices.front());
  auto families = physicalDevice.queueFamilies();
  auto family = std::ranges::find_if(families, [](const auto &candidate) {
    return candidate.queueCount() &&
           (candidate.graphics() || candidate.compute() || candidate.transfer());
  });
  ASSERT_NE(family, families.end());
  const auto familyIndex = family->index();
  family->requestQueue();
  const vkw::Device device(instance, std::move(physicalDevice));
  const auto &core = device.core<1, 0>();

  constexpr uint32_t wordCount = 64;
  constexpr VkDeviceSize byteCount = wordCount * sizeof(uint32_t);
  constexpr uint32_t pattern = 0x1234abcd;
  DeviceMemory memory{device};
  VkBufferCreateInfo bufferInfo{};
  bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
  bufferInfo.size = byteCount;
  bufferInfo.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
  bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
  const vkw::vk::Buffer buffer(device, bufferInfo);

  VkMemoryRequirements requirements{};
  core.vkGetBufferMemoryRequirements(device, buffer, &requirements);
  const auto &memoryProperties = device.physicalDevice().memoryProperties();
  constexpr auto hostFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                             VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
  uint32_t memoryType = 0;
  for (; memoryType < memoryProperties.memoryTypeCount; ++memoryType) {
    if ((requirements.memoryTypeBits & (1u << memoryType)) &&
        (memoryProperties.memoryTypes[memoryType].propertyFlags & hostFlags) ==
            hostFlags)
      break;
  }
  ASSERT_LT(memoryType, memoryProperties.memoryTypeCount);
  VkMemoryAllocateInfo allocationInfo{};
  allocationInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
  allocationInfo.allocationSize = requirements.size;
  allocationInfo.memoryTypeIndex = memoryType;
  ASSERT_EQ(core.vkAllocateMemory(device, &allocationInfo,
                                 vkw::HostAllocator::get(), &memory.handle),
            VK_SUCCESS);
  ASSERT_EQ(core.vkBindBufferMemory(device, buffer, memory.handle, 0), VK_SUCCESS);
  ASSERT_EQ(core.vkMapMemory(device, memory.handle, 0, byteCount, 0,
                            &memory.mapped), VK_SUCCESS);
  auto *words = static_cast<uint32_t *>(memory.mapped);
  std::fill_n(words, wordCount, 0u);

  vkw::CommandPool pool(device, VK_COMMAND_POOL_CREATE_TRANSIENT_BIT, familyIndex);
  const vkw::PrimaryCommandBuffer commands(pool);
  VkCommandBufferBeginInfo beginInfo{};
  beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
  beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
  ASSERT_EQ(core.vkBeginCommandBuffer(commands, &beginInfo), VK_SUCCESS);
  core.vkCmdFillBuffer(commands, buffer, 0, byteCount, pattern);
  VkMemoryBarrier barrier{};
  barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
  barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
  barrier.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
  core.vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT,
                           VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &barrier,
                           0, nullptr, 0, nullptr);
  ASSERT_EQ(core.vkEndCommandBuffer(commands), VK_SUCCESS);

  VkQueue queue = VK_NULL_HANDLE;
  core.vkGetDeviceQueue(device, familyIndex, 0, &queue);
  const VkCommandBuffer rawCommands = commands;
  VkSubmitInfo submitInfo{};
  submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
  submitInfo.commandBufferCount = 1;
  submitInfo.pCommandBuffers = &rawCommands;
  ASSERT_EQ(core.vkQueueSubmit(queue, 1, &submitInfo, VK_NULL_HANDLE), VK_SUCCESS);
  ASSERT_EQ(core.vkQueueWaitIdle(queue), VK_SUCCESS);
  for (uint32_t i = 0; i < wordCount; ++i)
    EXPECT_EQ(words[i], pattern) << "word " << i;
}
