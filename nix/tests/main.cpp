#include <vkw/Library.hpp>
#include <vkw/SPIRVModule.hpp>
#include <vkw/Surface.hpp>

#include <iostream>

static_assert(vkw::ExceptionsDisabled == !VKW_EXPECT_EXCEPTIONS);
#ifdef VKW_ENABLE_REFERENCE_GUARD
static_assert(VKW_EXPECT_REFERENCE_GUARD);
#else
static_assert(!VKW_EXPECT_REFERENCE_GUARD);
#endif

bool validationFromA();
bool validationFromB();

int main() {
  if (!validationFromA() || !validationFromB())
    return 4;
  uint32_t major = 0, minor = 0, revision = 0;
  vkw_getRuntimeVersion(&major, &minor, &revision);
  // Match the installed headers so releases need no test-side version bump.
  if (major != vkw::MajorVersion || minor != vkw::MinorVersion ||
      revision != vkw::RevVersion) {
    std::cerr << "Runtime version " << major << '.' << minor << '.' << revision
              << " does not match installed headers " << vkw::MajorVersion << '.'
              << vkw::MinorVersion << '.' << vkw::RevVersion << '\n';
    return 1;
  }

  // Exercise the linked SPIRV-Tools runtime without creating a Vulkan device.
  VKW_spvContext context = nullptr;
  if (vkw_createSpvContext(&context, nullptr, nullptr) != VKW_OK)
    return 2;
  vkw_destroySpvContext(context);

  // Loading the Vulkan loader needs no GPU/ICD. This checks Nix's dlopen RPATH.
  VKW_RTLoader loader = nullptr;
  if (vkw_loadVulkan(&loader) != VKW_OK)
    return 3;
  vkw_closeVulkan(loader);
  return 0;
}
