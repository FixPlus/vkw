#ifndef VKW_PIPELINEHANDLE_HPP
#define VKW_PIPELINEHANDLE_HPP

#include <vkw/ComputePipelineCreateInfo.hpp>
#include <vkw/GraphicsPipelineCreateInfo.hpp>
#include <vkw/PipelineCache.hpp>

#include <memory>

namespace vkw {

// Owns Vulkan pipeline handles; the device must outlive destruction.
/**
 *
 * @class Pipeline
 *
 * @brief Represents generic VkPipeline structure. It is advised to
 * use it's derived classes that represent specific pipelines.
 *
 *
 */

class Pipeline : public ReferenceGuard {
public:
  operator VkPipeline() const noexcept { return m_pipeline.get(); }

protected:
  Pipeline(
      Device &device,
      GraphicsPipelineCreateInfo const &createInfo) noexcept(ExceptionsDisabled)
      : m_pipeline(
            [&]() {
              VkPipeline pipeline = nullptr;
              VkGraphicsPipelineCreateInfo CI = createInfo;
              if (CI.renderPass == VK_NULL_HANDLE &&
                  (device.apiVersion() < ApiVersion(1, 3, 0) ||
                   device.physicalDevice()
                           .enabledVulkan13Features()
                           .dynamicRendering == VK_FALSE))
                postError(
                    LogicError("Dynamic rendering requires Vulkan 1.3 and the "
                               "enabled dynamicRendering feature"));
              VK_CHECK_RESULT(device.core<1, 0>().vkCreateGraphicsPipelines(
                  device, VK_NULL_HANDLE, 1, &CI, HostAllocator::get(),
                  &pipeline))
              return pipeline;
            }(),
            PipelineDestroyer{device}) {}
  Pipeline(
      Device &device,
      ComputePipelineCreateInfo const &createInfo) noexcept(ExceptionsDisabled)
      : m_pipeline(
            [&]() {
              VkPipeline pipeline = nullptr;
              VkComputePipelineCreateInfo CI = createInfo;
              VK_CHECK_RESULT(device.core<1, 0>().vkCreateComputePipelines(
                  device, VK_NULL_HANDLE, 1, &CI, HostAllocator::get(),
                  &pipeline))
              return pipeline;
            }(),
            PipelineDestroyer{device}) {}

  Pipeline(Device &device, GraphicsPipelineCreateInfo const &createInfo,
           PipelineCache const &cache) noexcept(ExceptionsDisabled)
      : m_pipeline(
            [&]() {
              VkPipeline pipeline = nullptr;
              VkGraphicsPipelineCreateInfo CI = createInfo;
              if (CI.renderPass == VK_NULL_HANDLE &&
                  (device.apiVersion() < ApiVersion(1, 3, 0) ||
                   device.physicalDevice()
                           .enabledVulkan13Features()
                           .dynamicRendering == VK_FALSE))
                postError(
                    LogicError("Dynamic rendering requires Vulkan 1.3 and the "
                               "enabled dynamicRendering feature"));
              VK_CHECK_RESULT(device.core<1, 0>().vkCreateGraphicsPipelines(
                  device, cache, 1, &CI, HostAllocator::get(), &pipeline))
              return pipeline;
            }(),
            PipelineDestroyer{device}) {}
  Pipeline(Device &device, ComputePipelineCreateInfo const &createInfo,
           PipelineCache const &cache) noexcept(ExceptionsDisabled)
      : m_pipeline(
            [&]() {
              VkPipeline pipeline = nullptr;
              VkComputePipelineCreateInfo CI = createInfo;
              VK_CHECK_RESULT(device.core<1, 0>().vkCreateComputePipelines(
                  device, cache, 1, &CI, HostAllocator::get(), &pipeline))
              return pipeline;
            }(),
            PipelineDestroyer{device}) {}

private:
  struct PipelineDestroyer {
    void operator()(VkPipeline pipeline) {
      if (!pipeline)
        return;
      device.get().core<1, 0>().vkDestroyPipeline(device.get(), pipeline,
                                                  HostAllocator::get());
    }
    StrongReference<Device> device;
  };
  std::unique_ptr<VkPipeline_T, PipelineDestroyer> m_pipeline;
};

/**
 *
 * @class GraphicsPipeline
 *
 * @brief Represents VKPipeline created by vkCreateGraphicsPipelines.
 *
 *
 */

class GraphicsPipeline final : public Pipeline {
public:
  GraphicsPipeline(
      Device &device,
      GraphicsPipelineCreateInfo const &createInfo) noexcept(ExceptionsDisabled)
      : Pipeline(device, createInfo) {}

  GraphicsPipeline(Device &device, GraphicsPipelineCreateInfo const &createInfo,
                   PipelineCache const &cache) noexcept(ExceptionsDisabled)
      : Pipeline(device, createInfo, cache) {}
};

/**
 *
 * @class ComputePipeline
 *
 * @brief Represents VkPipeline created by vkCreateComputePipelines.
 *
 *
 */

class ComputePipeline final : public Pipeline {
public:
  ComputePipeline(
      Device &device,
      ComputePipelineCreateInfo const &createInfo) noexcept(ExceptionsDisabled)
      : Pipeline(device, createInfo) {};

  ComputePipeline(Device &device, ComputePipelineCreateInfo const &createInfo,
                  PipelineCache const &cache) noexcept(ExceptionsDisabled)
      : Pipeline(device, createInfo, cache) {};
};

} // namespace vkw
#endif // VKW_PIPELINEHANDLE_HPP
