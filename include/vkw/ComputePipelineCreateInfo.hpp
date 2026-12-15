#ifndef VKW_COMPUTEPIPELINECREATEINFO_HPP
#define VKW_COMPUTEPIPELINECREATEINFO_HPP

#include <vkw/PipelineLayout.hpp>
#include <vkw/SpecializationConstants.hpp>
#include <vkw/Shader.hpp>

#include <utility>

namespace vkw {

// Owns specialization bytes; layout and shader are diagnostic borrows.
/**
 *
 * @class ComputePipelineCreateInfo
 *
 * @brief Is used to aggregate all needed data for
 * VkComputePipelineCreateInfo structure.
 *
 */

// Layout/shader references are diagnostic borrows. Specialization bytes are
// owned; converted pointers remain borrowed views of this builder.
class ComputePipelineCreateInfo {
public:
  ComputePipelineCreateInfo(PipelineLayout const &layout,
                            ComputeShader const &shader,
                            SpecializationConstants constants = {}) noexcept(ExceptionsDisabled)
      : m_layout(layout), m_shader(shader), m_constants(std::move(constants)) {}

  operator VkComputePipelineCreateInfo() const noexcept {
    VkComputePipelineCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    createInfo.pNext = nullptr;
    createInfo.layout = m_layout.get();
    createInfo.flags = 0; // TODO
    createInfo.stage.module = m_shader.get();
    createInfo.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    createInfo.stage.sType =
        VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    createInfo.stage.pNext = nullptr;
    createInfo.stage.pName = "main"; // TODO
    createInfo.stage.flags = 0;      // TODO
    if (!m_constants.empty())
      createInfo.stage.pSpecializationInfo = &m_constants.get();
    else
      createInfo.stage.pSpecializationInfo = nullptr;
    return createInfo;
  }

  auto &layout() const noexcept { return m_layout.get(); }

private:
  StrongReference<PipelineLayout const> m_layout;
  StrongReference<ComputeShader const> m_shader;
  SpecializationConstants m_constants;
};

} // namespace vkw
#endif // VKW_COMPUTEPIPELINECREATEINFO_HPP
