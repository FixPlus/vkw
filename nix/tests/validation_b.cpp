#include <vkw/Validation.hpp>

bool validationFromB() {
  using namespace vkw::debug;
  return __detail::severityConvert(MsgSeverity::Verbose | MsgSeverity::Info) ==
             (VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT) &&
         __detail::typeConvert(static_cast<unsigned>(MsgType::Performance)) == VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT &&
         __detail::toSeverity(VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT) == MsgSeverity::Info &&
         __detail::toType(VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT) == MsgType::Performance;
}
