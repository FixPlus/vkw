#pragma once
#include <vkw/Device.hpp>
#include <memory>
#include <stdexcept>

namespace vkw::workflows {
// No ICD override: applications retain normal Vulkan driver selection.
struct Context {
  Library library;
  Instance instance{library, {}};
  std::unique_ptr<Device> device;
  uint32_t family = 0;
  Context() {
    auto physicals = PhysicalDevice::enumerate(instance);
    for (auto &physical : physicals) {
      auto families = physical.queueFamilies();
      auto chosen = std::ranges::find_if(families, [](const auto &candidate) {
        return candidate.queueCount() && candidate.graphics() && candidate.compute();
      });
      if (chosen == families.end()) continue;
      family = chosen->index();
      chosen->requestQueue();
      device = std::make_unique<Device>(instance, std::move(physical));
      return;
    }
    throw std::runtime_error("No Vulkan device with a graphics/compute queue is available");
  }
};
} // namespace vkw::workflows
