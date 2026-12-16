#pragma once
#include "DispatchOverride.hpp"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string>
#include <vector>
#include <vkw/Validation.hpp>

// Test-only capture. A C callback records errors without calling GoogleTest or
// throwing across Vulkan. Assertions run on the test thread after device
// teardown.
class ValidationCapture {
public:
  static bool enabled() {
    return std::getenv("VKW_TEST_VALIDATION") != nullptr;
  }
  std::atomic<unsigned> errors{0};
  std::atomic<bool> lostDiagnostic{false};
  std::mutex mutex;
  std::vector<std::string> messages;
  static VKAPI_ATTR VkBool32 VKAPI_CALL callback(
      VkDebugUtilsMessageSeverityFlagBitsEXT severity,
      VkDebugUtilsMessageTypeFlagsEXT,
      const VkDebugUtilsMessengerCallbackDataEXT *data, void *user) noexcept {
    auto &capture = *static_cast<ValidationCapture *>(user);
    if (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) {
      ++capture.errors;
      try {
        std::lock_guard lock(capture.mutex);
        // Preserve the layer diagnostic even if an exceptions-off Vulkan error
        // terminates before fixture teardown can report the collected messages.
        std::fprintf(stderr, "%s: %s\n",
                     data->pMessageIdName ? data->pMessageIdName : "",
                     data->pMessage ? data->pMessage : "");
        std::fflush(stderr);
        capture.messages.emplace_back(
            std::string(data->pMessageIdName ? data->pMessageIdName : "") +
            ": " + (data->pMessage ? data->pMessage : ""));
      } catch (...) {
        capture.lostDiagnostic = true;
      }
      // Abort invalid API calls in the isolated negative control.
      return VK_TRUE;
    }
    return VK_FALSE;
  }
  VkDebugUtilsMessengerCreateInfoEXT messengerInfo() {
    VkDebugUtilsMessengerCreateInfoEXT info{};
    info.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
    info.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
    info.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                       VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                       VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
    info.pfnUserCallback = callback;
    info.pUserData = this;
    return info;
  }
  vkw::Instance create(vkw::Library &library, vkw::ApiVersion version) {
    vkw::InstanceCreateInfo info;
    info.requestApiVersion(version);
    if (!enabled())
      return vkw::Instance(library, info);
    // Wrapper capability checks make an absent layer/extension a hard failure.
    info.requestLayer(vkw::layer::KHRONOS_validation);
    info.requestExtension(vkw::ext::EXT_debug_utils);
    originalCreate = library.vkCreateInstance;
    active = this;
    DispatchOverride hook(library.vkCreateInstance, &createValidated);
    return vkw::Instance(library, info);
  }
  void attach(const vkw::Instance &instance) {
    using vkw::postError;
    using vkw::VulkanError;
    if (!enabled())
      return;
    auto info = messengerInfo();
    extension =
        std::make_unique<vkw::Extension<vkw::ext::EXT_debug_utils>>(instance);
    VK_CHECK_RESULT(extension->vkCreateDebugUtilsMessengerEXT(
        instance, &info, vkw::HostAllocator::get(), &messenger));
    owner = instance;
  }
  void close() {
    if (messenger) {
      extension->vkDestroyDebugUtilsMessengerEXT(owner, messenger,
                                                 vkw::HostAllocator::get());
      messenger = VK_NULL_HANDLE;
      extension.reset();
    }
  }
  ~ValidationCapture() { close(); }

private:
  inline static thread_local ValidationCapture *active = nullptr;
  inline static thread_local PFN_vkCreateInstance originalCreate = nullptr;
  static VKAPI_ATTR VkResult VKAPI_CALL
  createValidated(const VkInstanceCreateInfo *input,
                  const VkAllocationCallbacks *allocator, VkInstance *out) {
    auto copy = *input;
    const VkValidationFeatureEnableEXT sync =
        VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT;
    VkValidationFeaturesEXT features{};
    features.sType = VK_STRUCTURE_TYPE_VALIDATION_FEATURES_EXT;
    features.enabledValidationFeatureCount = 1;
    features.pEnabledValidationFeatures = &sync;
    features.pNext = input->pNext;
    auto debug = active->messengerInfo();
    debug.pNext = &features;
    copy.pNext = &debug;
    return originalCreate(&copy, allocator, out);
  }
  std::unique_ptr<vkw::Extension<vkw::ext::EXT_debug_utils>> extension;
  VkDebugUtilsMessengerEXT messenger = VK_NULL_HANDLE;
  VkInstance owner = VK_NULL_HANDLE;
};
