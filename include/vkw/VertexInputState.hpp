#ifndef VKW_VERTEXINPUTSTATE_HPP
#define VKW_VERTEXINPUTSTATE_HPP

#include <vkw/VertexBuffer.hpp>

#include <type_traits>

namespace vkw {

// Typed vertex input uses immutable static description arrays per template
// instantiation; base views borrow those arrays.
/**
 *
 * @class VertexInputStateCreateInfoBase
 *
 * @brief Base class for VertexInputStateCreateInfo structures
 *
 * @note Derived classes must provide storage for data referenced
 * by VkPipelineVertexInputStateCreateInfo.
 *
 *
 * You may want to add your own derived classes that will fit
 * your needs
 *
 */

class VertexInputStateCreateInfoBase : public ReferenceGuard {
public:
  operator VkPipelineVertexInputStateCreateInfo const &() const noexcept {
    return m_createInfo;
  }

  uint32_t totalAttributes() const noexcept {
    return m_createInfo.vertexAttributeDescriptionCount;
  }
  VkVertexInputAttributeDescription attribute(uint32_t index) const
      noexcept(ExceptionsDisabled) {
    if (index >= totalAttributes())
      postError(LogicError(
          "VertexInputStateCreateInfoBase::attribute(" + std::to_string(index) +
          ") exceeded pVertexAttributeDescriptions array bounds (size = " +
          std::to_string(totalAttributes()) + ")"));

    return m_createInfo.pVertexAttributeDescriptions[index];
  }

  uint32_t totalBindings() const noexcept {
    return m_createInfo.vertexBindingDescriptionCount;
  }
  VkVertexInputBindingDescription binding(uint32_t index) const
      noexcept(ExceptionsDisabled) {
    if (index >= totalBindings())
      postError(LogicError(
          "VertexInputStateCreateInfoBase::binding(" + std::to_string(index) +
          ") exceeded pVertexBindingDescriptions array bounds (size = " +
          std::to_string(totalBindings()) + ")"));

    return m_createInfo.pVertexBindingDescriptions[index];
  }

protected:
  VertexInputStateCreateInfoBase(
      uint32_t attributeDescCount,
      VkVertexInputAttributeDescription const *pAttributeDesc,
      uint32_t bindingDescCount,
      VkVertexInputBindingDescription const *pBindingDesc,
      VkPipelineVertexInputStateCreateFlags flags = 0) noexcept {

    m_createInfo.sType =
        VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    m_createInfo.pNext = nullptr;
    m_createInfo.flags = flags;
    m_createInfo.pVertexAttributeDescriptions = pAttributeDesc;
    m_createInfo.pVertexBindingDescriptions = pBindingDesc;
    m_createInfo.vertexAttributeDescriptionCount = attributeDescCount;
    m_createInfo.vertexBindingDescriptionCount = bindingDescCount;
  }

private:
  VkPipelineVertexInputStateCreateInfo m_createInfo{};
};

/**
 *
 * @class NullVertexInputState
 * @brief Implementation of VertexInputStateCreateInfoBase data holder.
 * Represents null vertex input state with no bindings at all. As such
 * state has only one possible configuration, it is implemented as singleton.
 *
 */

class NullVertexInputState final : public VertexInputStateCreateInfoBase {
public:
  /**
   * @return reference to statically created NullVertexInputState object
   */
  static NullVertexInputState &get() noexcept {
    static NullVertexInputState handle;
    return handle;
  }

private:
  NullVertexInputState() noexcept
      : VertexInputStateCreateInfoBase(0, nullptr, 0, nullptr, 0) {};
};

/**
 * @concept BindingPointDescriptionLike
 *
 * Used by @class VertexInputStateCreateInfo to check if parameters
 * representing VkVertexInputBindingDescription are satisfy following
 * constraints:
 *
 *   1. Class must have static constexpr @member 'binding' of type
 *   uint32_t, representing binding number.
 *   2. Class must have static constexpr @member 'value' of type
 *   VkVertexInputBindingDescription, representing binding info.
 *   3. Class must have 'Attributes' name alias for class that
 *   satisfy @concept AttributeArray.
 *
 */

template <typename T>
concept BindingPointDescriptionLike = requires(T desc) {
  T::binding;
  requires std::same_as<std::remove_cv_t<decltype(T::binding)>, uint32_t>;
  T::value;
  requires std::same_as<std::remove_cv_t<decltype(T::value)>,
                        VkVertexInputBindingDescription>;
  typename T::Attributes;
} && AttributeArray<typename T::Attributes>;

/**
 *
 * @class per_vertex
 * @brief Implementation of BindingPointDescriptionLike class that represents
 * input binding description with inputRate=VK_VERTEX_INPUT_RATE_VERTEX
 *
 * @tparam T is AttributeArray structure type.
 * @tparam bindingT is uint32_t constant representing binding number.
 */

template <AttributeArray T, uint32_t bindingT = 0> struct per_vertex {
  using Attributes = T;
  constexpr static const uint32_t binding = bindingT;
  constexpr static const VkVertexInputBindingDescription value = {
      .binding = binding,
      .stride = sizeof(T),
      .inputRate = VK_VERTEX_INPUT_RATE_VERTEX};
};

/**
 *
 * @class per_instance
 * @brief Implementation of BindingPointDescriptionLike class that represents
 * input binding description with inputRate=VK_VERTEX_INPUT_RATE_INSTANCE.
 *
 * @tparam T is AttributeArray structure type.
 * @tparam bindingT is uint32_t constant representing binding number.
 */

template <AttributeArray T, uint32_t bindingT = 0> struct per_instance {
  using Attributes = T;
  constexpr static const uint32_t binding = bindingT;
  constexpr static const VkVertexInputBindingDescription value = {
      .binding = binding,
      .stride = sizeof(T),
      .inputRate = VK_VERTEX_INPUT_RATE_INSTANCE};
};

/**
 *
 * @class VertexInputStateCreateInfo
 * @brief Implementation of VertexInputStateCreateInfoBase data holder.
 * Used when vertex input state is known in compile time and can be
 * represented by a pack of BindingPointDescriptionLike structure types.
 *
 * @tparam Bindings is a pack of BindingPointDescriptionLike structure types.
 */

template <BindingPointDescriptionLike... Bindings>
class VertexInputStateCreateInfo final : public VertexInputStateCreateInfoBase {
private:
  template <BindingPointDescriptionLike First,
            BindingPointDescriptionLike Second,
            BindingPointDescriptionLike... Rest>
  constexpr static uint32_t m_total_attributes() {
    return First::Attributes::count() + m_total_attributes<Second, Rest...>();
  }

  template <BindingPointDescriptionLike First>
  constexpr static uint32_t m_total_attributes() {
    return First::Attributes::count();
  }

public:
  VertexInputStateCreateInfo(VkPipelineVertexInputStateCreateFlags flags = 0)
      : VertexInputStateCreateInfoBase(m_total_attributes<Bindings...>(),
                                       m_AttributeDescHolder,
                                       sizeof...(Bindings), m_bind_desc) {}

private:
  struct M_AttributeDescHolder {

    M_AttributeDescHolder() { m_init_array<Bindings...>(); }

    operator VkVertexInputAttributeDescription const *() const {
      return m_attr_desc;
    }

  private:
    template <BindingPointDescriptionLike M_binding,
              BindingPointDescriptionLike M_dummy,
              BindingPointDescriptionLike... M_bindings>
    void m_init_array(uint32_t initIndex = 0, uint32_t location = 0) noexcept {
      uint32_t offset = 0u;
      for (uint32_t i = initIndex;
           i < initIndex + M_binding::Attributes::count(); ++i) {
        auto attrType = M_binding::Attributes::getAttrType(i - initIndex);
        m_attr_desc[i].binding = M_binding::binding;
        m_attr_desc[i].location = location;
        m_attr_desc[i].offset = offset;
        m_attr_desc[i].format = format_of(attrType);
        location += locations_hold(attrType);
        offset += size_of(attrType);
      }
      m_init_array<M_dummy, M_bindings...>(
          initIndex + M_binding::Attributes::count(), location);
    }

    template <BindingPointDescriptionLike M_binding>
    void m_init_array(uint32_t initIndex = 0, uint32_t location = 0) noexcept {
      uint32_t offset = 0u;
      for (uint32_t i = initIndex;
           i < initIndex + M_binding::Attributes::count(); ++i) {
        auto attrType = M_binding::Attributes::getAttrType(i - initIndex);
        m_attr_desc[i].binding = M_binding::binding;
        m_attr_desc[i].location = location;
        m_attr_desc[i].offset = offset;
        m_attr_desc[i].format = format_of(attrType);
        location += locations_hold(attrType);
        offset += size_of(attrType);
      }
    }
    VkVertexInputAttributeDescription
        m_attr_desc[m_total_attributes<Bindings...>()]{};
  };

  static const M_AttributeDescHolder m_AttributeDescHolder;

  constexpr static const VkVertexInputBindingDescription
      m_bind_desc[sizeof...(Bindings)] = {Bindings::value...};
};

template <BindingPointDescriptionLike... Bindings>
typename VertexInputStateCreateInfo<Bindings...>::M_AttributeDescHolder const
    VertexInputStateCreateInfo<Bindings...>::m_AttributeDescHolder = {};

} // namespace vkw
#endif // VKW_VERTEXINPUTSTATE_HPP
