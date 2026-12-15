#include <vkw/Validation.hpp>

bool validationFromA() {
  using namespace vkw::debug;
  return __detail::severityConvert(MsgSeverity::Warning | MsgSeverity::Error) ==
             (VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) &&
         __detail::typeConvert(MsgType::General | MsgType::Validation) ==
             (VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT) &&
         __detail::toSeverity(VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) == MsgSeverity::Error &&
         __detail::toType(VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT) == MsgType::Validation;
}
