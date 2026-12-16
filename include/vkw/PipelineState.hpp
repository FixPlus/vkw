#ifndef VKW_PIPELINESTATE_HPP
#define VKW_PIPELINESTATE_HPP

#include <vkw/Vulkan.hpp>

#include <utility>

namespace vkw {

// Fixed state values and owned dynamic-rendering attachment formats.
/*
 *
 * Following structures represent:
 *
 * INPUT ASSEMBLY STATE DESCRIPTION
 *
 */

class InputAssemblyStateCreateInfo final {
public:
  InputAssemblyStateCreateInfo(
      VkPrimitiveTopology topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
      VkBool32 restartEnable = false) noexcept {
    m_createInfo.sType =
        VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    m_createInfo.pNext = nullptr;
    m_createInfo.topology = topology;
    m_createInfo.primitiveRestartEnable = restartEnable;
    m_createInfo.flags = 0;
  }

  operator VkPipelineInputAssemblyStateCreateInfo const &() const noexcept {
    return m_createInfo;
  }

  VkPrimitiveTopology topology() const noexcept {
    return m_createInfo.topology;
  }

  bool isPrimitivesRestartEnabled() const noexcept {
    return m_createInfo.primitiveRestartEnable != VK_FALSE;
  }

private:
  VkPipelineInputAssemblyStateCreateInfo m_createInfo{};
};

/*
 *
 * Following structures represent:
 *
 * RASTERIZATION STATE DESCRIPTION
 *
 */

class RasterizationStateCreateInfo final {
public:
  RasterizationStateCreateInfo(
      VkBool32 depthClampEnable = VK_FALSE,
      VkBool32 rasterizerDiscardEnable = VK_FALSE,
      VkPolygonMode polygonMode = VK_POLYGON_MODE_FILL,
      VkCullModeFlags cullMode = VK_CULL_MODE_NONE,
      VkFrontFace frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
      VkBool32 depthBiasEnable = false, float depthBiasConstantFactor = 0,
      float depthBiasClamp = 0, float depthBiasSlopeFactor = 0,
      float lineWidth = 1.0f) noexcept {
    m_createInfo.sType =
        VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    m_createInfo.pNext = nullptr;
    m_createInfo.flags = 0;
    m_createInfo.depthClampEnable = depthClampEnable;
    m_createInfo.rasterizerDiscardEnable = rasterizerDiscardEnable;
    m_createInfo.polygonMode = polygonMode;
    m_createInfo.cullMode = cullMode;
    m_createInfo.frontFace = frontFace;
    m_createInfo.depthBiasEnable = depthBiasEnable;
    m_createInfo.depthBiasConstantFactor = depthBiasConstantFactor;
    m_createInfo.depthBiasClamp = depthBiasClamp;
    m_createInfo.depthBiasSlopeFactor = depthBiasSlopeFactor;
    m_createInfo.lineWidth = lineWidth;
  }

  operator VkPipelineRasterizationStateCreateInfo const &() const noexcept {
    return m_createInfo;
  }

private:
  VkPipelineRasterizationStateCreateInfo m_createInfo{};
};

/*
 *
 * Following structures represent:
 *
 * DEPTH TEST STATE DESCRIPTION
 *
 */

class DepthTestStateCreateInfo final {
public:
  DepthTestStateCreateInfo(VkCompareOp compareOp, bool writeEnable,
                           float minDepth = 0.0f,
                           float maxDepth = 1.0f) noexcept {
    m_createInfo.depthCompareOp = compareOp;
    m_createInfo.depthWriteEnable = writeEnable;
    m_createInfo.minDepthBounds = minDepth;
    m_createInfo.maxDepthBounds = maxDepth;
  }
  operator VkPipelineDepthStencilStateCreateInfo const &() const noexcept {
    return m_createInfo;
  }

private:
  VkPipelineDepthStencilStateCreateInfo m_createInfo{};
};

class RenderingFormatInfo final {
public:
  RenderingFormatInfo() {
    m_info.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    m_info.pNext = nullptr;
  }
  RenderingFormatInfo(RenderingFormatInfo &&another)
      : m_info(another.m_info),
        m_colorAttachments(std::move(another.m_colorAttachments)) {
    m_info.pColorAttachmentFormats = m_colorAttachments.data();
  }
  RenderingFormatInfo(const RenderingFormatInfo &another)
      : m_info(another.m_info), m_colorAttachments(another.m_colorAttachments) {
    m_info.pColorAttachmentFormats = m_colorAttachments.data();
  }
  RenderingFormatInfo &operator=(RenderingFormatInfo &&another) {
    if (this == &another)
      return *this;
    m_info = another.m_info;
    m_colorAttachments = std::move(another.m_colorAttachments);
    m_info.pColorAttachmentFormats = m_colorAttachments.data();
    return *this;
  }
  RenderingFormatInfo &operator=(const RenderingFormatInfo &another) {
    if (this == &another)
      return *this;
    RenderingFormatInfo tmp{another};
    *this = std::move(tmp);
    return *this;
  }

  VkPipelineRenderingCreateInfo const &get() const noexcept { return m_info; }

  RenderingFormatInfo &addColorAttachment(VkFormat format, bool active) {
    if (active)
      postError(LogicError("Multiview is unsupported; pass false for "
                           "attachment view-mask flags"));
    auto index = m_colorAttachments.size();
    m_colorAttachments.emplace_back(format);
    m_info.colorAttachmentCount = index + 1;
    m_info.pColorAttachmentFormats = m_colorAttachments.data();
    return *this;
  }

  RenderingFormatInfo &addDepthAttachment(VkFormat format) {
    m_info.depthAttachmentFormat = format;
    return *this;
  }

  RenderingFormatInfo &addStencilAttachment(VkFormat format) {
    m_info.stencilAttachmentFormat = format;
    return *this;
  }

  size_t numColorAttachments() const { return m_colorAttachments.size(); }

private:
  VkPipelineRenderingCreateInfo m_info{};
  cntr::vector<VkFormat, 4> m_colorAttachments;
};

} // namespace vkw
#endif // VKW_PIPELINESTATE_HPP
