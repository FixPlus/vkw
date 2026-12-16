#ifndef VKW_PIPELINELAYOUT_HPP
#define VKW_PIPELINELAYOUT_HPP

#include <vkw/DescriptorSet.hpp>

#include <algorithm>
#include <iterator>
#include <span>

namespace vkw {

// Owns layout-handle and push-constant arrays; descriptor layouts are
// diagnostic borrows.
/**
 *
 * @class PipelineLayoutInfo
 *
 * @brief Holds info needed for initialization of VkPipelineLayout
 *
 *
 */

class PipelineLayoutInfo {
public:
  explicit PipelineLayoutInfo(VkPipelineLayoutCreateFlags flags = 0) noexcept(
      ExceptionsDisabled)
      : m_flags(flags) {
    m_initRaw();
  }
  template <forward_range_of<DescriptorSetLayout const> T>
  explicit PipelineLayoutInfo(
      T const &setLayouts,
      std::span<const VkPushConstantRange> pushConstants = {},
      VkPipelineLayoutCreateFlags flags = 0) noexcept(ExceptionsDisabled)
      : m_flags(flags) {
    std::copy(pushConstants.begin(), pushConstants.end(),
              std::back_inserter(m_pushConstants));
    auto layouts = ranges::make_subrange<const DescriptorSetLayout>(setLayouts);
    using Layouts = decltype(layouts);
    std::ranges::transform(layouts.begin(), layouts.end(),
                           std::back_inserter(m_descriptorLayouts),
                           [](auto const &layout) {
                             return StrongReference<const DescriptorSetLayout>(
                                 Layouts::get(layout));
                           });
    m_initRaw();
  }

  // overload for 1 element case
  explicit PipelineLayoutInfo(
      DescriptorSetLayout const &setLayout,
      std::span<const VkPushConstantRange> pushConstants = {},
      VkPipelineLayoutCreateFlags flags = 0) noexcept(ExceptionsDisabled)
      : m_flags(flags) {
    std::copy(pushConstants.begin(), pushConstants.end(),
              std::back_inserter(m_pushConstants));
    m_descriptorLayouts.emplace_back(setLayout);
    m_initRaw();
  }

  bool operator==(PipelineLayoutInfo const &rhs) const noexcept {
    if (m_flags != rhs.m_flags ||
        m_descriptorLayouts.size() != rhs.m_descriptorLayouts.size())
      return false;
    auto rhsLayoutIter = rhs.m_descriptorLayouts.begin();
    return std::all_of(m_descriptorLayouts.begin(), m_descriptorLayouts.end(),
                       [&rhsLayoutIter](DescriptorSetLayout const &layout) {
                         return layout == *(rhsLayoutIter++);
                       });
  }

  bool operator!=(PipelineLayoutInfo const &rhs) const noexcept {
    return !(*this == rhs);
  }

  auto begin() noexcept { return m_descriptorLayouts.begin(); }

  auto end() noexcept { return m_descriptorLayouts.end(); }

  auto begin() const noexcept { return m_descriptorLayouts.begin(); }

  auto end() const noexcept { return m_descriptorLayouts.end(); }

  auto info() const noexcept {
    VkPipelineLayoutCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    createInfo.pNext = nullptr;
    createInfo.flags = m_flags;
    createInfo.setLayoutCount = m_rawLayout.size();
    createInfo.pSetLayouts = m_rawLayout.data();
    // TODO : verify push constant ranges against the device limits
    createInfo.pushConstantRangeCount = m_pushConstants.size();
    createInfo.pPushConstantRanges = m_pushConstants.data();
    return createInfo;
  }

private:
  void m_initRaw() noexcept(ExceptionsDisabled) {
    std::transform(m_descriptorLayouts.begin(), m_descriptorLayouts.end(),
                   std::back_inserter(m_rawLayout),
                   [](auto &layout) -> VkDescriptorSetLayout {
                     return layout.operator const vkw::DescriptorSetLayout &();
                   });
  }

  cntr::vector<StrongReference<DescriptorSetLayout const>, 4>
      m_descriptorLayouts{};
  cntr::vector<VkDescriptorSetLayout, 4> m_rawLayout{};
  cntr::vector<VkPushConstantRange, 4> m_pushConstants{};
  VkPipelineLayoutCreateFlags m_flags{};
};

/**
 *
 * @class PipelineLayout
 *
 * @brief Represents vulkan's VkPipelineLayout structure.
 *
 *
 */

class PipelineLayout : public PipelineLayoutInfo, public vk::PipelineLayout {
public:
  explicit PipelineLayout(
      Device const &device,
      VkPipelineLayoutCreateFlags flags = 0) noexcept(ExceptionsDisabled)
      : PipelineLayoutInfo(flags), vk::PipelineLayout(device, info()) {}
  PipelineLayout(
      Device const &device,
      PipelineLayoutInfo const &configuration) noexcept(ExceptionsDisabled)
      : PipelineLayoutInfo(configuration), vk::PipelineLayout(device, info()) {}

  template <forward_range_of<DescriptorSetLayout const> T>
  PipelineLayout(
      Device const &device, T const &setLayouts,
      std::span<const VkPushConstantRange> pushConstants = {},
      VkPipelineLayoutCreateFlags flags = 0) noexcept(ExceptionsDisabled)
      : PipelineLayoutInfo(setLayouts, pushConstants, flags),
        vk::PipelineLayout(device, info()) {}

  // overload for 1 element case
  PipelineLayout(
      Device const &device, DescriptorSetLayout const &setLayout,
      std::span<const VkPushConstantRange> pushConstants = {},
      VkPipelineLayoutCreateFlags flags = 0) noexcept(ExceptionsDisabled)
      : PipelineLayoutInfo(setLayout, pushConstants, flags),
        vk::PipelineLayout(device, info()) {}

  bool operator==(PipelineLayout const &rhs) const noexcept {
    return PipelineLayoutInfo::operator==(rhs);
  }

  bool operator!=(PipelineLayout const &rhs) const noexcept {
    return !(*this == rhs);
  }
};

} // namespace vkw
#endif // VKW_PIPELINELAYOUT_HPP
