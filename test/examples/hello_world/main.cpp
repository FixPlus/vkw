#include "../../workflows/Context.hpp"
#include "../../fixtures/Shaders.hpp"
#include <vkw/SPIRVModule.hpp>
#include <iostream>

int main() try {
  vkw::workflows::Context context;
  vkw::SPIRVModule module(vkw::fixtures::computeSpirv);
  vkw::SPIRVModuleInfo reflected(module);
  if (reflected.entryPoints().size() != 1 ||
      (*reflected.entryPoints().begin()).stage() != VK_SHADER_STAGE_COMPUTE_BIT)
    throw std::runtime_error("Unexpected embedded shader entry point");
  std::cout << "vkw " << context.library.runtimeVersion() << ", Vulkan "
            << context.library.instanceAPIVersion() << ", device "
            << context.device->physicalDevice().properties().deviceName << '\n';
  return 0;
} catch (const std::exception &error) {
  std::cerr << error.what() << '\n';
  return 1;
}
