#pragma once
#include <vkw/FrameBuffer.hpp>

inline vkw::RenderPassCreateInfo colorPassInfo() {
  vkw::RenderPassCreateInfoBuilder builder(1);
  auto color = builder.addAttachment(VK_FORMAT_R8G8B8A8_UNORM, VK_SAMPLE_COUNT_1_BIT,
      VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_STORE,
      VK_ATTACHMENT_LOAD_OP_DONT_CARE, VK_ATTACHMENT_STORE_OP_DONT_CARE,
      VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
  builder.addSubpass().addColorAttachment(color, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
  return vkw::RenderPassCreateInfo(std::move(builder));
}
struct RenderTarget {
  vkw::Image<vkw::COLOR, vkw::I2D> image;
  vkw::ImageView<vkw::COLOR, vkw::V2D> view;
  vkw::RenderPass pass;
  vkw::FrameBuffer frame;
  RenderTarget(vkw::Device &device, vkw::DeviceAllocator &allocator)
      : image(allocator, vkw::AllocationCreateInfo{.usage = VMA_MEMORY_USAGE_AUTO},
              VK_FORMAT_R8G8B8A8_UNORM, 2, 2, 1, 1, 1, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT),
        view(device, image, VK_FORMAT_R8G8B8A8_UNORM),
        pass(device, colorPassInfo()), frame([&] {
          vkw::FrameBufferInfo info(pass, 2, 2);
          info.addAttachment(view);
          return info;
        }()) {}
};
