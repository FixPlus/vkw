#pragma once
#include <vkw/CommandRecorder.hpp>
#include <vkw/Queue.hpp>
#include "../fixtures/Shaders.hpp"
#include <array>
#include <optional>
#include <stdexcept>
#include <vector>

namespace vkw::workflows {
inline constexpr uint32_t renderWidth = 8, renderHeight = 8;
struct Position : AttributeBase<VertexAttributeType::VEC3F> {
  float xyz[3];
  Position(float x, float y, float z) : xyz{x, y, z} {}
};
inline RenderPassCreateInfo offscreenPassInfo() {
  RenderPassCreateInfoBuilder builder(1);
  auto color = builder.addAttachment(VK_FORMAT_R8G8B8A8_UNORM, VK_SAMPLE_COUNT_1_BIT,
      VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_STORE,
      VK_ATTACHMENT_LOAD_OP_DONT_CARE, VK_ATTACHMENT_STORE_OP_DONT_CARE,
      VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
  auto depth = builder.addAttachment(VK_FORMAT_D32_SFLOAT, VK_SAMPLE_COUNT_1_BIT,
      VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_DONT_CARE,
      VK_ATTACHMENT_LOAD_OP_DONT_CARE, VK_ATTACHMENT_STORE_OP_DONT_CARE,
      VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
  auto &subpass = builder.addSubpass();
  subpass.addColorAttachment(color, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL)
      .addDepthAttachment(depth, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
  // The outgoing dependency also makes the automatic final layout transition
  // available to the following transfer read.
  builder.addDependency(&subpass, nullptr,
      VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
      VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT, 0);
  return RenderPassCreateInfo(std::move(builder));
}
inline std::vector<uint8_t> render(Device &device, uint32_t family,
                                   bool indexed = false, bool dynamic = false,
                                   std::array<uint64_t, 2> *samples = nullptr) {
  std::optional<OcclusionQuery> query;
  if (samples) query.emplace(device, 1);
  auto allocator = DeviceAllocator::createDefault(device);
  AllocationCreateInfo local{.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};
  Image<COLOR, I2D> color(*allocator, local, VK_FORMAT_R8G8B8A8_UNORM,
      renderWidth, renderHeight, 1, 1, 1,
      VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
  Image<DEPTH, I2D> depth(*allocator, local, VK_FORMAT_D32_SFLOAT,
      renderWidth, renderHeight, 1, 1, 1, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT);
  ImageView<COLOR, V2D> colorView(device, color, color.format());
  ImageView<DEPTH, V2D> depthView(device, depth, depth.format());
  std::optional<RenderPass> pass;
  std::optional<FrameBuffer> frame;
  if (!dynamic) {
    pass.emplace(device, offscreenPassInfo());
    FrameBufferInfo info(*pass, renderWidth, renderHeight);
    info.addAttachment(colorView);
    info.addAttachment(depthView);
    frame.emplace(info);
  }
  AllocationCreateInfo host{
      .flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT,
      .usage = VMA_MEMORY_USAGE_AUTO_PREFER_HOST,
      .requiredFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT};
  Buffer<uint8_t> readback(*allocator, renderWidth * renderHeight * 4,
      VK_BUFFER_USAGE_TRANSFER_DST_BIT, host);
  VertexBuffer<Position> vertices(*allocator, 6, host);
  const std::array positions{Position{-.75f,-.75f,.25f}, Position{.75f,-.75f,.25f}, Position{0,.75f,.25f},
                            Position{-.75f,-.75f,.75f}, Position{.75f,-.75f,.75f}, Position{0,.75f,.75f}};
  std::copy(positions.begin(), positions.end(), vertices.mapped().begin());
  vertices.flush();
  IndexBuffer<VK_INDEX_TYPE_UINT16> indices(*allocator, 6, host);
  for (uint16_t i = 0; i < 6; ++i) indices.mapped()[i] = i;
  indices.flush();
  const VkPushConstantRange push{VK_SHADER_STAGE_FRAGMENT_BIT, 0, 16};
  std::array<std::reference_wrapper<const DescriptorSetLayout>, 0> noSets;
  PipelineLayoutInfo layoutInfo(noSets, {&push, 1});
  PipelineLayout layout(device, layoutInfo);
  VertexShader vertex(device, SPIRVModule(fixtures::vertexSpirv));
  FragmentShader fragment(device, SPIRVModule(fixtures::fragmentSpirv));
  VertexInputStateCreateInfo<per_vertex<Position>> vertexInput;
  RenderingFormatInfo formats;
  formats.addColorAttachment(color.format(), false).addDepthAttachment(depth.format());
  std::optional<GraphicsPipelineCreateInfo> pipelineInfo;
  if (dynamic) pipelineInfo.emplace(formats, layout);
  else pipelineInfo.emplace(*pass, layout);
  pipelineInfo->addShader(vertex).addShader(fragment).addVertexInputState(vertexInput)
      .addDepthTestState(DepthTestStateCreateInfo(VK_COMPARE_OP_LESS, true))
      .addDynamicState(VK_DYNAMIC_STATE_VIEWPORT).addDynamicState(VK_DYNAMIC_STATE_SCISSOR);
  GraphicsPipeline pipeline(device, *pipelineInfo);
  CommandPool pool(device, VK_COMMAND_POOL_CREATE_TRANSIENT_BIT, family);
  PrimaryCommandBuffer commands(pool);
  {
    BufferRecorder recording(commands, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);
    {
      auto transfer = recording.beginTransferPass();
      if (query) transfer.resetQuery(*query);
      VkMemoryBarrier inputs{.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
          .srcAccessMask = VK_ACCESS_HOST_WRITE_BIT,
          .dstAccessMask = VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT | VK_ACCESS_INDEX_READ_BIT};
      transfer.memoryBarrier(VK_PIPELINE_STAGE_HOST_BIT, VK_PIPELINE_STAGE_VERTEX_INPUT_BIT, {&inputs, 1});
      if (dynamic) {
        std::array<VkImageMemoryBarrier, 2> barriers{};
        for (auto &barrier : barriers) {
          barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
          barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
          barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        }
        barriers[0].newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        barriers[0].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        barriers[0].image = color; barriers[0].subresourceRange = color.completeSubresourceRange();
        barriers[1].newLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        barriers[1].dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        barriers[1].image = depth; barriers[1].subresourceRange = depth.completeSubresourceRange();
        transfer.imageMemoryBarrier(VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
            VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
            VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT, barriers);
      }
    }
    auto drawScene = [&](RenderPassRecorder &recorder) {
      if (query) recorder.beginQuery(*query, 0, 0);
      recorder.bindPipeline(pipeline);
      VkViewport viewport{0, 0, float(renderWidth), float(renderHeight), 0, 1};
      VkRect2D scissor{{0, 0}, {renderWidth, renderHeight}};
      recorder.setViewports({&viewport, 1}); recorder.setScissors({&scissor, 1});
      recorder.bindVertexBuffer(vertices, 0, 0);
      if (indexed) recorder.bindIndexBuffer(indices, 0);
      std::array<float, 4> red{1, 0, 0, 1}, green{0, 1, 0, 1};
      recorder.pushConstant(layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, red);
      if (indexed) recorder.drawIndexed(3); else recorder.draw(3);
      recorder.pushConstant(layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, green);
      if (indexed) recorder.drawIndexed(3, 1, 3); else recorder.draw(3, 1, 3);
      if (query) recorder.endQuery(*query, 0);
    };
    VkClearValue colorClear{}; colorClear.color.float32[3] = 1;
    VkClearValue depthClear{}; depthClear.depthStencil = {1.0f, 0};
    if (dynamic) {
      RenderingInfo rendering;
      rendering.setRenderArea({{0, 0}, {renderWidth, renderHeight}});
      VkRenderingAttachmentInfo colorAttachment{.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
          .imageView = colorView, .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
          .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, .storeOp = VK_ATTACHMENT_STORE_OP_STORE, .clearValue = colorClear};
      VkRenderingAttachmentInfo depthAttachment{.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
          .imageView = depthView, .imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
          .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, .storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE, .clearValue = depthClear};
      rendering.addColorAttachment(colorAttachment, false).addDepthAttachment(depthAttachment);
      auto recorder = recording.beginRenderPass(rendering);
      drawScene(recorder);
    } else {
      std::array clears{colorClear, depthClear};
      auto recorder = recording.beginRenderPass(*frame, frame->getFullRenderArea(), false, clears);
      drawScene(recorder);
    }
    auto transfer = recording.beginTransferPass();
    VkImageMemoryBarrier colorReady{.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, .dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT,
        .oldLayout = dynamic ? VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
        .newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = color, .subresourceRange = color.completeSubresourceRange()};
    transfer.imageMemoryBarrier(VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, {&colorReady, 1});
    VkBufferImageCopy copy{.bufferOffset = 0, .bufferRowLength = 0, .bufferImageHeight = 0,
        .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
        .imageOffset = {0, 0, 0}, .imageExtent = {renderWidth, renderHeight, 1}};
    transfer.copyImageToBuffer(color, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback, {&copy, 1});
    VkBufferMemoryBarrier ready{.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, .dstAccessMask = VK_ACCESS_HOST_READ_BIT,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .buffer = readback, .offset = 0, .size = VK_WHOLE_SIZE};
    transfer.bufferMemoryBarrier(VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT, {&ready, 1});
  }
  Queue queue(device, family, 0);
  Fence fence(device);
  SubmitInfo submission; submission.addCommands(commands);
  queue.submit(submission, fence);
  if (!fence.wait()) throw std::runtime_error("Render fence timed out");
  if (samples) {
    std::array<uint64_t, 1> wide{};
    std::array<uint32_t, 1> narrow{};
    query->getResults(wide); query->getResults(narrow);
    *samples = {wide[0], narrow[0]};
  }
  readback.invalidate();
  auto pixels = readback.mapped();
  return {pixels.begin(), pixels.begin() + renderWidth * renderHeight * 4};
}
} // namespace vkw::workflows
