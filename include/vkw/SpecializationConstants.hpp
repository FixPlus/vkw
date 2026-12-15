#ifndef VKW_SPECIALIZATIONCONSTANTS_HPP
#define VKW_SPECIALIZATIONCONSTANTS_HPP

#include <vkw/Vulkan.hpp>

#include <algorithm>
#include <cstring>
#include <type_traits>

namespace vkw {

// Owns entry and byte arrays; get() returns a view into this object.
/**
 *
 * @class SpecializationConstants
 *
 * @brief Represents VkSpecializationInfo structure.
 *
 *
 */

class SpecializationConstants final {
public:
  SpecializationConstants() = default;

  bool empty() const noexcept { return m_entries.empty(); }

  template <typename T>
    requires std::is_trivially_copyable_v<T>
  void addConstant(T const &constant,
                   uint32_t id) noexcept(ExceptionsDisabled) {
    if constexpr (std::is_same_v<std::remove_cv_t<T>, bool>) {
      // VUID-VkSpecializationMapEntry-constantID-00776: boolean uses VkBool32.
      VkBool32 encoded = constant ? VK_TRUE : VK_FALSE;
      return addConstant(encoded, id);
    }
    constexpr auto size = sizeof(constant);
    if (std::find_if(m_entries.begin(), m_entries.end(),
                     [id](VkSpecializationMapEntry const &entry) {
                       return entry.constantID == id;
                     }) != m_entries.end())
      postError(LogicError(
          "Trying to assign duplicate specialization constants. id = " +
          std::to_string(id)));

    auto offset = m_data.size();
    m_data.resize(offset + size);
    memcpy(m_data.data() + offset, &constant, size);

    VkSpecializationMapEntry newEntry{};
    newEntry.constantID = id;
    newEntry.size = size;
    newEntry.offset = offset;
    m_entries.push_back(newEntry);
  }

  void clear() {
    m_entries.clear();
    m_data.clear();
  }

  operator VkSpecializationInfo() const noexcept {
    VkSpecializationInfo info{};
    info.mapEntryCount = m_entries.size();
    info.pMapEntries = m_entries.data();
    info.dataSize = m_data.size();
    info.pData = m_data.data();

    return info;
  }

  // Views borrow this storage until mutation, assignment, move or destruction.
  // Rebuild a view after copying/moving the owner. Conversion itself does not
  // invalidate the bytes, but get() overwrites the cached descriptor.
  const VkSpecializationInfo &get() const noexcept {
    m_view = static_cast<VkSpecializationInfo>(*this);
    return m_view;
  }

private:
  mutable VkSpecializationInfo m_view{};
  cntr::vector<VkSpecializationMapEntry, 3> m_entries;
  cntr::vector<unsigned char, 64> m_data;
};

} // namespace vkw
#endif // VKW_SPECIALIZATIONCONSTANTS_HPP
