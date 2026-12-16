#include <gtest/gtest.h>
#include <vkw/CommandRecorder.hpp>
#include <vkw/Queue.hpp>
#include "DeviceFixture.hpp"
#include <array>

namespace {
using StagingImageTest = DeviceFixture;
TEST_F(StagingImageTest, RoundTripsPaddedLinearRowsThroughAnOptimalImage) {
  constexpr uint32_t width=7, height=5, rowBytes=width*4;
  auto allocator = vkw::DeviceAllocator::createDefault(*device);
  vkw::StagingImage upload(*allocator,VK_FORMAT_R8G8B8A8_UNORM,width,height);
  vkw::Image<vkw::COLOR,vkw::I2D> optimal(*allocator,{.usage=VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE},
      VK_FORMAT_R8G8B8A8_UNORM,width,height,1,1,1,VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT);
  vkw::StagingImage download(*allocator,VK_FORMAT_R8G8B8A8_UNORM,width,height);
  auto checkLayout = [&](const vkw::StagingImage &image) {
    EXPECT_TRUE(image.mappable());
    EXPECT_FALSE(image.mapped().empty());
    EXPECT_GE(image.subresourceLayout().rowPitch,rowBytes);
    EXPECT_LE(image.subresourceLayout().offset + (height-1)*image.subresourceLayout().rowPitch+rowBytes,image.mapped().size());
    EXPECT_EQ(image.fullInfo().initialLayout,VK_IMAGE_LAYOUT_PREINITIALIZED);
  };
  checkLayout(upload);checkLayout(download);
  EXPECT_NE(static_cast<VkImage>(upload), VK_NULL_HANDLE);
  auto value=[](uint32_t x,uint32_t y,uint32_t channel) {return uint8_t(11*x+17*y+23*channel);};
  for(uint32_t y=0;y<height;++y) for(uint32_t x=0;x<width;++x) for(uint32_t c=0;c<4;++c)
    upload.mapped()[upload.subresourceLayout().offset+y*upload.subresourceLayout().rowPitch+4*x+c]=value(x,y,c);
  upload.flush();
  vkw::CommandPool pool(*device,VK_COMMAND_POOL_CREATE_TRANSIENT_BIT,familyIndex);
  vkw::PrimaryCommandBuffer commands(pool);
  auto barrier=[](const vkw::ImageInterface &image,VkImageLayout oldLayout,VkImageLayout newLayout,
      VkAccessFlags src,VkAccessFlags dst) {
    return VkImageMemoryBarrier{.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
      .srcAccessMask=src,.dstAccessMask=dst,.oldLayout=oldLayout,.newLayout=newLayout,
      .srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,
      .image=static_cast<VkImage>(image),.subresourceRange=image.completeSubresourceRange()};
  };
  {
    vkw::BufferRecorder recording(commands,VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);
    auto transfer=recording.beginTransferPass();
    const std::array initial{
      barrier(upload,VK_IMAGE_LAYOUT_PREINITIALIZED,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,VK_ACCESS_HOST_WRITE_BIT,VK_ACCESS_TRANSFER_READ_BIT),
      barrier(optimal,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,0,VK_ACCESS_TRANSFER_WRITE_BIT),
      barrier(download,VK_IMAGE_LAYOUT_PREINITIALIZED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,0,VK_ACCESS_TRANSFER_WRITE_BIT)};
    transfer.imageMemoryBarrier(VK_PIPELINE_STAGE_HOST_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,initial);
    const VkImageCopy copy{.srcSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.srcOffset={0,0,0},
      .dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.dstOffset={0,0,0},.extent={width,height,1}};
    transfer.copyImageToImage(upload,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,optimal,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,{&copy,1});
    const auto ready=barrier(optimal,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_TRANSFER_READ_BIT);
    transfer.imageMemoryBarrier(VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,{&ready,1});
    transfer.copyImageToImage(optimal,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,download,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,{&copy,1});
    const auto host=barrier(download,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_GENERAL,VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_HOST_READ_BIT);
    transfer.imageMemoryBarrier(VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,{&host,1});
  }
  vkw::Queue queue(*device,familyIndex,0);
  vkw::Fence fence(*device);
  vkw::SubmitInfo submission;submission.addCommands(commands);queue.submit(submission,fence);
  ASSERT_TRUE(fence.wait());download.invalidate();
  for(uint32_t y=0;y<height;++y) for(uint32_t x=0;x<width;++x) for(uint32_t c=0;c<4;++c)
    EXPECT_EQ(download.mapped()[download.subresourceLayout().offset+y*download.subresourceLayout().rowPitch+4*x+c],value(x,y,c));
}
} // namespace
