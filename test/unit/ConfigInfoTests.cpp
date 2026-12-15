#include <cstring>
#include <gtest/gtest.h>
#include <vkw/DescriptorSet.hpp>
#include <vkw/Pipeline.hpp>

TEST(BuilderInfoTest, DescriptorPoolCopiesAndMovesOwnTheirSizes) {
  const VkDescriptorPoolSize sizes[] = {{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 7}};
  vkw::DescriptorPoolInfo info(3, sizes);
  auto copy = info;
  EXPECT_NE(copy.info().pPoolSizes, info.info().pPoolSizes);
  auto moved = std::move(copy);
  info = vkw::DescriptorPoolInfo(1, {});
  EXPECT_EQ(moved.info().maxSets, 3u);
  ASSERT_EQ(moved.info().poolSizeCount, 1u);
  EXPECT_EQ(moved.info().pPoolSizes[0].descriptorCount, 7u);
  info = moved;
  EXPECT_NE(info.info().pPoolSizes, moved.info().pPoolSizes);
}
TEST(BuilderInfoTest, EmptyDescriptorWriteIsFullyInitialized) {
  alignas(
      vkw::DescriptorWrite) unsigned char storage[sizeof(vkw::DescriptorWrite)];
  std::memset(storage, 0xa5, sizeof(storage));
  auto *write =
      new (storage) vkw::DescriptorWrite(3, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER);
  auto raw = write->get();
  EXPECT_EQ(raw.dstSet, VK_NULL_HANDLE);
  EXPECT_EQ(raw.pTexelBufferView, nullptr);
  EXPECT_EQ(raw.descriptorCount, 0u);
  EXPECT_EQ(raw.dstBinding, 3u);
  write->~DescriptorWrite();
}
TEST(BuilderInfoTest, BooleanSpecializationUsesVulkanBooleanWidth) {
  vkw::SpecializationConstants values;
  values.addConstant(true, 0);
  values.addConstant(false, 1);
  auto raw = values.get();
  ASSERT_EQ(raw.dataSize, 2 * sizeof(VkBool32));
  EXPECT_EQ(raw.pMapEntries[0].size, sizeof(VkBool32));
  VkBool32 data[2];
  std::memcpy(data, raw.pData, sizeof(data));
  EXPECT_EQ(data[0], VK_TRUE);
  EXPECT_EQ(data[1], VK_FALSE);
}
