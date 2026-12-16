#ifndef VKW_GRAPHICSPIPELINECREATEINFO_HPP
#define VKW_GRAPHICSPIPELINECREATEINFO_HPP

#include <vkw/PipelineLayout.hpp>
#include <vkw/PipelineState.hpp>
#include <vkw/RenderPass.hpp>
#include <vkw/Shader.hpp>
#include <vkw/SpecializationConstants.hpp>
#include <vkw/VertexInputState.hpp>

#include <algorithm>
#include <functional>
#include <optional>
#include <span>
#include <tuple>
#include <type_traits>

namespace vkw {

// Owns shader views, specialization bytes and fixed-state arrays; layout,
// shaders, pass and vertex input are borrowed.
/**
 *
 * @class GraphicsPipelineCreateInfo
 *
 * @brief Is used to aggregate all needed data for
 * VkGraphicsPipelineCreateInfo structure.
 *
 */

// Borrows layout/shader/vertex-input objects and owns specialization bytes.
// Vulkan views must be rebuilt after moves/assignments; serialize conversions.
class GraphicsPipelineCreateInfo {
private:
  template <typename Stage>
  using ShaderInfo =
      std::pair<StrongReference<const Stage>, SpecializationConstants>;
  template <typename... Stage>
  using ShaderInfos = std::tuple<std::optional<ShaderInfo<Stage>>...>;

  template <typename Stage> static auto &m_getStage(auto &&infos) {
    return std::get<std::optional<ShaderInfo<Stage>>>(infos);
  }

public:
  GraphicsPipelineCreateInfo(
      RenderPass const &renderPass,
      PipelineLayout const &layout) noexcept(ExceptionsDisabled)
      : m_renderPass(&renderPass), m_layout(layout) {
    if (renderPass.subpassCount() != 1)
      postError(LogicError(
          "Graphics pipelines require exactly one render-pass subpass"));
    m_init(m_renderPass->numColorAttachments());
  }
  GraphicsPipelineCreateInfo(
      RenderingFormatInfo const &renderInfo,
      PipelineLayout const &layout) noexcept(ExceptionsDisabled)
      : m_layout(layout), m_renderingFormatinfo(renderInfo) {
    m_init(m_renderingFormatinfo->numColorAttachments());
  }

  GraphicsPipelineCreateInfo &
  addDepthTestState(DepthTestStateCreateInfo depthTest) noexcept {
    auto dTest =
        depthTest.operator const VkPipelineDepthStencilStateCreateInfo &();
    m_depthStencilState.depthTestEnable = VK_TRUE;
    m_depthStencilState.depthWriteEnable = dTest.depthWriteEnable;
    m_depthStencilState.depthCompareOp = dTest.depthCompareOp;
    m_depthStencilState.minDepthBounds = dTest.minDepthBounds;
    m_depthStencilState.maxDepthBounds = dTest.maxDepthBounds;
    return *this;
  }

  template <typename Stage>
    requires(std::same_as<Stage, VertexShader> ||
             std::same_as<Stage, FragmentShader>)
  GraphicsPipelineCreateInfo &addShader(
      Stage const &shader, SpecializationConstants const &constants = {},
      VkPipelineShaderStageCreateFlags flags = 0) noexcept(ExceptionsDisabled) {
    auto &shaderInfo = m_getStage<Stage>(m_shaders);
    if (shaderInfo.has_value()) {
      VkShaderModule module = shaderInfo->first.get();
      auto newEnd =
          std::remove_if(m_shaderStages.begin(), m_shaderStages.end(),
                         [module](VkPipelineShaderStageCreateInfo info) {
                           return info.module == module;
                         });

      m_shaderStages.erase(newEnd, m_shaderStages.end());
    }
    VkPipelineShaderStageCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    createInfo.pNext = nullptr;
    createInfo.module = shader;
    createInfo.pName = "main";
    createInfo.flags = flags;
    createInfo.stage = shader.stage();

    m_shaderStages.push_back(createInfo);
    shaderInfo.emplace(shader, constants);
    return *this;
  }

  GraphicsPipelineCreateInfo &addVertexInputState(
      VertexInputStateCreateInfoBase const &vertexInputState) noexcept {
    m_vertexInputStateCreateInfo = vertexInputState;
    return *this;
  }

  GraphicsPipelineCreateInfo &addInputAssemblyState(
      InputAssemblyStateCreateInfo const &inputAssemblyState) noexcept {
    m_inputAssemblyStateCreateInfo = inputAssemblyState;
    return *this;
  }

  GraphicsPipelineCreateInfo &addRasterizationState(
      RasterizationStateCreateInfo const &rasterizationState) noexcept {
    m_rasterizationStateCreateInfo = rasterizationState;
    return *this;
  }

  GraphicsPipelineCreateInfo &
  addBlendState(VkPipelineColorBlendAttachmentState state,
                uint32_t attachment) noexcept(ExceptionsDisabled) {
    if (attachment >= m_blendStates.size())
      postError(LogicError("Blend color attachment is out of range"));
    m_blendStates[attachment] = state;
    return *this;
  }

  GraphicsPipelineCreateInfo &
  addDynamicState(VkDynamicState state) noexcept(ExceptionsDisabled) {
    if (std::find(m_dynStates.begin(), m_dynStates.end(), state) ==
        m_dynStates.end()) {
      m_dynStates.emplace_back(state);
    }
    return *this;
  }
  GraphicsPipelineCreateInfo &
  enableMultisampling(VkSampleCountFlagBits sampleCount,
                      bool alphaToCoverageEnable,
                      bool alphaToOneEnable) noexcept(ExceptionsDisabled) {
    switch (sampleCount) {
    case VK_SAMPLE_COUNT_1_BIT:
    case VK_SAMPLE_COUNT_2_BIT:
    case VK_SAMPLE_COUNT_4_BIT:
    case VK_SAMPLE_COUNT_8_BIT:
    case VK_SAMPLE_COUNT_16_BIT:
    case VK_SAMPLE_COUNT_32_BIT:
    case VK_SAMPLE_COUNT_64_BIT:
      break;
    default:
      postError(LogicError("Invalid rasterization sample count"));
    }
    m_multisampleState.rasterizationSamples = sampleCount;
    m_multisampleState.alphaToCoverageEnable = alphaToCoverageEnable;
    m_multisampleState.alphaToOneEnable = alphaToOneEnable;
    return *this;
  };

  GraphicsPipelineCreateInfo &
  enableSampleRateShading(float minRate) noexcept(ExceptionsDisabled) {
    if (m_multisampleState.rasterizationSamples == VK_SAMPLE_COUNT_1_BIT) {
      postError(LogicError{"enableSampleRateShading() cannot be called if "
                           "multisampling is not enabled"});
    }
    if (!(minRate >= 0.0f && minRate <= 1.0f))
      postError(
          LogicError("Minimum sample shading must be between zero and one"));
    if (layout()
            .parent()
            .physicalDevice()
            .enabledFeatures()
            .sampleRateShading == VK_FALSE) {
      postError(LogicError{"enableSampleRateShading() cannot be called if "
                           "sampleRateShading feature is not enabled"});
    }

    m_multisampleState.sampleShadingEnable = VK_TRUE;
    m_multisampleState.minSampleShading = minRate;
    return *this;
  }

  GraphicsPipelineCreateInfo &
  setSampleMask(std::span<VkSampleMask> mask) noexcept(ExceptionsDisabled) {
    if (m_multisampleState.rasterizationSamples == VK_SAMPLE_COUNT_1_BIT) {
      postError(LogicError{"setSampleMask() cannot be called if "
                           "multisampling is not enabled"});
    }
    auto getProperMaskLength = [](VkSampleCountFlagBits samples) {
      switch (samples) {
      case VK_SAMPLE_COUNT_64_BIT:
        return 2;
      default:
        return 1;
      }
    };
    if (mask.size() !=
        getProperMaskLength(m_multisampleState.rasterizationSamples)) {
      postError(
          LogicError{"mask provided to setSampleMask() has incorrect size"});
    }
    m_sampleMask.clear();
    std::copy(mask.begin(), mask.end(), std::back_inserter(m_sampleMask));
    return *this;
  }

  operator VkGraphicsPipelineCreateInfo() const noexcept(ExceptionsDisabled) {
    const size_t maskWords =
        m_multisampleState.rasterizationSamples == VK_SAMPLE_COUNT_64_BIT ? 2
                                                                          : 1;
    if (!m_sampleMask.empty() && m_sampleMask.size() != maskWords)
      postError(LogicError(
          "Stored sample mask does not match rasterization sample count"));
    m_multisampleState.pSampleMask =
        m_sampleMask.empty() ? nullptr : m_sampleMask.data();
    m_colorBlendState.attachmentCount = m_blendStates.size();
    m_colorBlendState.pAttachments = m_blendStates.data();
    m_dynamicState.dynamicStateCount = m_dynStates.size();
    m_dynamicState.pDynamicStates = m_dynStates.data();
    VkGraphicsPipelineCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    createInfo.pNext =
        m_renderingFormatinfo ? &m_renderingFormatinfo->get() : nullptr;
    createInfo.flags = 0;
    createInfo.renderPass = m_renderPass ? *m_renderPass : nullptr;
    createInfo.layout = m_layout.get();
    // multiple subpasses are not supported.
    createInfo.subpass = 0;
    createInfo.pColorBlendState = &m_colorBlendState;
    createInfo.pDepthStencilState = &m_depthStencilState;
    createInfo.pDynamicState = &m_dynamicState;
    createInfo.pViewportState = &m_viewportState;
    createInfo.pInputAssemblyState = &m_inputAssemblyStateCreateInfo;
    createInfo.pMultisampleState = &m_multisampleState;
    createInfo.pRasterizationState = &m_rasterizationStateCreateInfo;
    createInfo.pTessellationState =
        nullptr; // TODO: implement tesselation shader support
    createInfo.pVertexInputState =
        &(m_vertexInputStateCreateInfo.get()
              .operator const VkPipelineVertexInputStateCreateInfo &());
    auto applySpecConstants = [this](auto &&shader) {
      if (!shader)
        return;
      auto &&[shaderRef, constants] = *shader;
      VkShaderModule shadMod = shaderRef.get();
      auto foundInfo =
          std::ranges::find_if(m_shaderStages, [&shadMod](auto &&stage) {
            return stage.module == shadMod;
          });
      assert(foundInfo != m_shaderStages.end());
      foundInfo->pSpecializationInfo =
          constants.empty() ? nullptr : &constants.get();
    };
    std::apply([&](auto &&...shaders) { (applySpecConstants(shaders), ...); },
               m_shaders);

    createInfo.stageCount = m_shaderStages.size();
    createInfo.pStages = m_shaderStages.data();
    return createInfo;
  }

  VertexInputStateCreateInfoBase const &vertexInputState() const noexcept {
    return m_vertexInputStateCreateInfo;
  }

  VkPipelineInputAssemblyStateCreateInfo inputAssemblyState() const noexcept {
    return m_inputAssemblyStateCreateInfo;
  }

  VkPipelineRasterizationStateCreateInfo rasterizationState() const noexcept {
    return m_rasterizationStateCreateInfo;
  }

  PipelineLayout const &layout() const noexcept { return m_layout; }

  RenderPass const *pass() const noexcept { return m_renderPass; }

  template <typename Stage>
    requires(std::same_as<Stage, VertexShader> ||
             std::same_as<Stage, FragmentShader>)
  auto shader() const noexcept(ExceptionsDisabled) {
    return m_getStage<Stage>(m_shaders);
  }

  void clearShaders() {
    std::apply([](auto &&...shdrs) { (shdrs.reset(), ...); }, m_shaders);
    m_shaderStages.clear();
  }

private:
  void m_init(unsigned numColors) {

    m_inputAssemblyStateCreateInfo = vkw::InputAssemblyStateCreateInfo{};
    m_rasterizationStateCreateInfo = vkw::RasterizationStateCreateInfo{};

    // Default MultisampleStateCreateInfo
    m_multisampleState.sampleShadingEnable = VK_FALSE;
    m_multisampleState.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    m_multisampleState.sType =
        VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    m_multisampleState.pNext = nullptr;
    m_multisampleState.flags = 0;

    // Default Depth/stencil state create info
    m_depthStencilState.sType =
        VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    m_depthStencilState.pNext = nullptr;
    m_depthStencilState.depthTestEnable = VK_FALSE;
    m_depthStencilState.depthWriteEnable = VK_FALSE;
    m_depthStencilState.stencilTestEnable = VK_FALSE;
    m_depthStencilState.depthBoundsTestEnable = VK_FALSE;

    // Default Color blending state create info
    m_colorBlendState.sType =
        VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    m_colorBlendState.pNext = nullptr;
    m_colorBlendState.flags = 0;
    m_colorBlendState.attachmentCount = numColors;
    VkPipelineColorBlendAttachmentState state{};
    state.blendEnable = VK_FALSE;
    state.colorWriteMask = 0xf;
    m_blendStates.resize(m_colorBlendState.attachmentCount, state);
    m_colorBlendState.pAttachments = m_blendStates.data();
    m_colorBlendState.logicOpEnable = VK_FALSE;

    m_viewportState.sType =
        VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    m_viewportState.pNext = nullptr;
    m_viewportState.flags = 0;
    m_viewportState.viewportCount = m_viewportState.scissorCount = 1;

    m_dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    m_dynamicState.pNext = nullptr;
    m_dynamicState.dynamicStateCount = 0;
    m_dynamicState.pDynamicStates = nullptr;
    m_dynamicState.flags = 0;
  }

  RenderPass const *m_renderPass = nullptr;
  StrongReference<PipelineLayout const> m_layout;

  // Shader Stages
  // TODO: support other shader stages
  mutable cntr::vector<VkPipelineShaderStageCreateInfo, 2> m_shaderStages;
  ShaderInfos<VertexShader, FragmentShader> m_shaders;

  // Fixed pipeline stages

  vkw::StrongReference<VertexInputStateCreateInfoBase const>
      m_vertexInputStateCreateInfo = NullVertexInputState::get();
  VkPipelineInputAssemblyStateCreateInfo m_inputAssemblyStateCreateInfo;
  VkPipelineRasterizationStateCreateInfo m_rasterizationStateCreateInfo;

  mutable VkPipelineMultisampleStateCreateInfo m_multisampleState{};
  cntr::vector<VkSampleMask, 2> m_sampleMask;
  VkPipelineDepthStencilStateCreateInfo m_depthStencilState{};
  mutable VkPipelineColorBlendStateCreateInfo m_colorBlendState{};
  cntr::vector<VkPipelineColorBlendAttachmentState, 2> m_blendStates{};

  // TODO: support configure for viewport state
  VkPipelineViewportStateCreateInfo m_viewportState{};

  // dynamic rendering
  std::optional<RenderingFormatInfo> m_renderingFormatinfo;
  // dynamic states

  mutable VkPipelineDynamicStateCreateInfo m_dynamicState{};
  cntr::vector<VkDynamicState, 4> m_dynStates;
};

} // namespace vkw
#endif // VKW_GRAPHICSPIPELINECREATEINFO_HPP
