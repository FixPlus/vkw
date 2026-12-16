#include "DeviceFixture.hpp"
#include "DispatchOverride.hpp"
#include "RenderTarget.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <gtest/gtest.h>
#include <string_view>
#include <vkw/Buffer.hpp>
#include <vkw/CommandRecorder.hpp>
#include <vkw/Validation.hpp>

namespace {
void reportFatal(const vkw::Error &error) {
  auto code = error.codeString();
  std::fprintf(stderr, "%.*s: %s", int(code.size()), code.data(), error.what());
  std::fflush(stderr);
  std::_Exit(82);
}

template <typename Function>
void expectFatal(Function &&function, const char *diagnostic) {
  auto style = ::testing::FLAGS_gtest_death_test_style;
  ::testing::FLAGS_gtest_death_test_style = "threadsafe";
  EXPECT_EXIT(
      {
        vkw::addIrrecoverableErrorCallback(reportFatal);
        function();
      },
      ::testing::ExitedWithCode(82), diagnostic);
  ::testing::FLAGS_gtest_death_test_style = style;
}

template <typename Error, typename Function>
void expectError(Function &&function, const char *diagnostic) {
#ifdef VKW_ENABLE_EXCEPTIONS
  try {
    function();
    ADD_FAILURE() << "Expected wrapper error";
  } catch (const Error &error) {
    EXPECT_NE(std::string_view(error.what()).find(diagnostic),
              std::string_view::npos);
  }
#else
  // Re-exec rather than fork-only: driver-backed cases may have worker threads.
  auto style = ::testing::FLAGS_gtest_death_test_style;
  ::testing::FLAGS_gtest_death_test_style = "threadsafe";
  EXPECT_EXIT(
      {
        vkw::addIrrecoverableErrorCallback(reportFatal);
        function();
      },
      ::testing::ExitedWithCode(82), diagnostic);
  ::testing::FLAGS_gtest_death_test_style = style;
#endif
}

struct FakeState {
  bool debugUtils = false;
  PFN_vkDebugUtilsMessengerCallbackEXT callback = nullptr;
  void *userData = nullptr;
  unsigned messengersDestroyed = 0;
  bool nullProcedure = false, missingGlobal = false, missingInstance = false,
       failCreate = false;
  unsigned loadersDestroyed = 0, createCalls = 0, created = 0, destroyed = 0;
} fake;
VKAPI_ATTR VkResult VKAPI_CALL enumerateVersion(uint32_t *version) {
  *version = VK_API_VERSION_1_0;
  return VK_SUCCESS;
}
VKAPI_ATTR VkResult VKAPI_CALL enumerateLayers(uint32_t *count,
                                               VkLayerProperties *out) {
  *count = fake.debugUtils ? 1 : 0;
  if (out && *count) {
    *out = {};
    std::strcpy(out->layerName, "VK_LAYER_KHRONOS_validation");
  }
  return VK_SUCCESS;
}
VKAPI_ATTR VkResult VKAPI_CALL enumerateExtensions(const char *layer,
                                                   uint32_t *count,
                                                   VkExtensionProperties *out) {
  *count = fake.debugUtils && !layer ? 1 : 0;
  if (out && *count) {
    *out = {};
    std::strcpy(out->extensionName, "VK_EXT_debug_utils");
  }
  return VK_SUCCESS;
}
VKAPI_ATTR VkResult VKAPI_CALL
createMessenger(VkInstance, const VkDebugUtilsMessengerCreateInfoEXT *info,
                const VkAllocationCallbacks *, VkDebugUtilsMessengerEXT *out) {
  fake.callback = info->pfnUserCallback;
  fake.userData = info->pUserData;
  *out = reinterpret_cast<VkDebugUtilsMessengerEXT>(uintptr_t{2});
  return VK_SUCCESS;
}
VKAPI_ATTR void VKAPI_CALL destroyMessenger(VkInstance,
                                            VkDebugUtilsMessengerEXT,
                                            const VkAllocationCallbacks *) {
  ++fake.messengersDestroyed;
}
VKAPI_ATTR VkResult VKAPI_CALL createInstance(const VkInstanceCreateInfo *,
                                              const VkAllocationCallbacks *,
                                              VkInstance *instance) {
  ++fake.createCalls;
  if (fake.failCreate) {
    *instance = VK_NULL_HANDLE;
    return VK_ERROR_INITIALIZATION_FAILED;
  }
  *instance = reinterpret_cast<VkInstance>(uintptr_t{1});
  ++fake.created;
  return VK_SUCCESS;
}
VKAPI_ATTR void VKAPI_CALL destroyInstance(VkInstance,
                                           const VkAllocationCallbacks *) {
  ++fake.destroyed;
}
VKAPI_ATTR void VKAPI_CALL neverCalled() {}
VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL getAddress(VkInstance instance,
                                                    const char *name) {
  if (fake.missingGlobal &&
      std::strcmp(name, "vkEnumerateInstanceVersion") == 0)
    return nullptr;
  if (instance && fake.missingInstance &&
      std::strcmp(name, "vkEnumeratePhysicalDevices") == 0)
    return nullptr;
#define ENTRY(symbol, function)                                                \
  if (std::strcmp(name, symbol) == 0)                                          \
  return reinterpret_cast<PFN_vkVoidFunction>(&function)
  ENTRY("vkEnumerateInstanceVersion", enumerateVersion);
  ENTRY("vkEnumerateInstanceLayerProperties", enumerateLayers);
  ENTRY("vkEnumerateInstanceExtensionProperties", enumerateExtensions);
  ENTRY("vkCreateInstance", createInstance);
  ENTRY("vkDestroyInstance", destroyInstance);
  ENTRY("vkCreateDebugUtilsMessengerEXT", createMessenger);
  ENTRY("vkDestroyDebugUtilsMessengerEXT", destroyMessenger);
#undef ENTRY
  // Other core entries are loaded but never invoked before the injected error.
  return &neverCalled;
}
class FakeLoader final : public vkw::VulkanLibraryLoader {
public:
  ~FakeLoader() override { ++fake.loadersDestroyed; }
  PFN_vkGetInstanceProcAddr getInstanceProcAddr() override {
    return fake.nullProcedure ? nullptr : &getAddress;
  }
};
class FakeLoaderTest : public testing::Test {
  void SetUp() override { fake = {}; }
};
TEST_F(FakeLoaderTest, RejectsNullProcedureAndReleasesLoader) {
  fake.nullProcedure = true;
  expectError<vkw::VulkanLoadError>(
      [] { vkw::Library library(std::make_unique<FakeLoader>()); },
      "vkGetInstanceProcAddr");
  if constexpr (!vkw::ExceptionsDisabled) {
    EXPECT_EQ(fake.loadersDestroyed, 1u);
  }
}
TEST_F(FakeLoaderTest, RejectsMissingRequiredGlobalEntry) {
  fake.missingGlobal = true;
  expectError<vkw::VulkanLoadError>(
      [] { vkw::Library library(std::make_unique<FakeLoader>()); },
      "vkEnumerateInstanceVersion");
  if constexpr (!vkw::ExceptionsDisabled) {
    EXPECT_EQ(fake.loadersDestroyed, 1u);
  }
}
TEST_F(FakeLoaderTest, RejectsUnavailableExtensionBeforeCreatingHandle) {
  vkw::Library library(std::make_unique<FakeLoader>());
  vkw::InstanceCreateInfo info;
  info.requestExtension(vkw::ext::KHR_surface);
  expectError<vkw::ExtensionUnsupported>(
      [&] { vkw::Instance instance(library, info); }, "VK_KHR_surface");
  EXPECT_EQ(fake.createCalls, 0u);
  EXPECT_EQ(fake.destroyed, 0u);
}
TEST_F(FakeLoaderTest, RejectsUnsupportedApiBeforeCreatingHandle) {
  vkw::Library library(std::make_unique<FakeLoader>());
  vkw::InstanceCreateInfo info;
  info.requestApiVersion({1, 1, 0});
  expectError<vkw::ApiVersionUnsupported>(
      [&] { vkw::Instance instance(library, info); }, "1.1.0");
  EXPECT_EQ(fake.createCalls, 0u);
}
TEST_F(FakeLoaderTest, FailingCreateDoesNotDestroyAnUncreatedHandle) {
  fake.failCreate = true;
  vkw::Library library(std::make_unique<FakeLoader>());
  expectError<vkw::VulkanError>([&] { vkw::Instance instance(library, {}); },
                                "ERROR_INITIALIZATION_FAILED");
  EXPECT_EQ(fake.created, 0u);
  EXPECT_EQ(fake.destroyed, 0u);
  if constexpr (!vkw::ExceptionsDisabled) {
    EXPECT_EQ(fake.createCalls, 1u);
  }
}
TEST_F(FakeLoaderTest, MissingInstanceEntryCleansPartiallyConstructedInstance) {
  fake.missingInstance = true;
  {
    vkw::Library library(std::make_unique<FakeLoader>());
    expectError<vkw::VulkanSymbolMissing>(
        [&] { vkw::Instance instance(library, {}); },
        "vkEnumeratePhysicalDevices");
    if constexpr (!vkw::ExceptionsDisabled) {
      EXPECT_EQ(fake.created, 1u);
      EXPECT_EQ(fake.destroyed, 1u);
    }
  }
  EXPECT_EQ(fake.loadersDestroyed, 1u);
}

unsigned bufferDestroys = 0, poolDestroys = 0, mapCalls = 0, unmapCalls = 0;
PFN_vkDestroyBuffer destroyBufferOriginal;
PFN_vkDestroyCommandPool destroyPoolOriginal;
PFN_vkGetDeviceProcAddr lookupOriginal;
PFN_vkMapMemory mapOriginal;
PFN_vkUnmapMemory unmapOriginal;
bool failMapping = false;
VKAPI_ATTR VkResult VKAPI_CALL failBuffer(VkDevice, const VkBufferCreateInfo *,
                                          const VkAllocationCallbacks *,
                                          VkBuffer *out) {
  *out = VK_NULL_HANDLE;
  return VK_ERROR_OUT_OF_DEVICE_MEMORY;
}
VKAPI_ATTR void VKAPI_CALL destroyBuffer(
    VkDevice device, VkBuffer buffer, const VkAllocationCallbacks *allocator) {
  ++bufferDestroys;
  destroyBufferOriginal(device, buffer, allocator);
}
VKAPI_ATTR VkResult VKAPI_CALL failCommands(VkDevice,
                                            const VkCommandBufferAllocateInfo *,
                                            VkCommandBuffer *out) {
  *out = VK_NULL_HANDLE;
  return VK_ERROR_OUT_OF_POOL_MEMORY;
}
VKAPI_ATTR void VKAPI_CALL destroyPool(VkDevice device, VkCommandPool pool,
                                       const VkAllocationCallbacks *allocator) {
  ++poolDestroys;
  destroyPoolOriginal(device, pool, allocator);
}
VKAPI_ATTR VkResult VKAPI_CALL mapMemory(VkDevice device, VkDeviceMemory memory,
                                         VkDeviceSize offset, VkDeviceSize size,
                                         VkMemoryMapFlags flags,
                                         void **mapped) {
  ++mapCalls;
  if (failMapping) {
    *mapped = nullptr;
    return VK_ERROR_MEMORY_MAP_FAILED;
  }
  return mapOriginal(device, memory, offset, size, flags, mapped);
}
VKAPI_ATTR void VKAPI_CALL unmapMemory(VkDevice device, VkDeviceMemory memory) {
  ++unmapCalls;
  unmapOriginal(device, memory);
}
VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL
interceptDeviceLookup(VkDevice device, const char *name) {
  if (std::strcmp(name, "vkMapMemory") == 0)
    return reinterpret_cast<PFN_vkVoidFunction>(&mapMemory);
  if (std::strcmp(name, "vkUnmapMemory") == 0)
    return reinterpret_cast<PFN_vkVoidFunction>(&unmapMemory);
  return lookupOriginal(device, name);
}
using FakeDispatchTest = DeviceFixture;
unsigned endCalls = 0;
VKAPI_ATTR VkResult VKAPI_CALL failBegin(VkCommandBuffer,
                                         const VkCommandBufferBeginInfo *) {
  return VK_ERROR_INITIALIZATION_FAILED;
}
VKAPI_ATTR VkResult VKAPI_CALL captureUnexpectedEnd(VkCommandBuffer) {
  ++endCalls;
  return VK_SUCCESS;
}
TEST_F(FakeDispatchTest, FailedBeginDoesNotEndUnstartedPrimaryOrSecondary) {
  auto &core = const_cast<vkw::DeviceCore<1, 0> &>(device->core<1, 0>());
  auto allocator = vkw::DeviceAllocator::createDefault(*device);
  RenderTarget target(*device, *allocator);
  vkw::CommandPool pool(*device, VK_COMMAND_POOL_CREATE_TRANSIENT_BIT,
                        familyIndex);
  vkw::PrimaryCommandBuffer primary(pool);
  vkw::SecondaryCommandBuffer secondary(pool);
  DispatchOverride begin(core.vkBeginCommandBuffer, &failBegin);
  DispatchOverride end(core.vkEndCommandBuffer, &captureUnexpectedEnd);
  endCalls = 0;
  expectError<vkw::VulkanError>(
      [&] { vkw::BufferRecorder recording(primary, 0); },
      "ERROR_INITIALIZATION_FAILED");
  expectError<vkw::VulkanError>(
      [&] { vkw::RenderPassRecorder recording(secondary, target.frame); },
      "ERROR_INITIALIZATION_FAILED");
  EXPECT_EQ(endCalls, 0u);
}
VKAPI_ATTR void VKAPI_CALL noFeatures(VkPhysicalDevice,
                                      VkPhysicalDeviceFeatures *features) {
  *features = {};
}
TEST_F(FakeDispatchTest, RejectsDeterministicallyUnavailableFeature) {
  auto &core = const_cast<vkw::InstanceCore<1, 0> &>(instance.core<1, 0>());
  DispatchOverride query(core.vkGetPhysicalDeviceFeatures, &noFeatures);
  auto devices = vkw::PhysicalDevice::enumerate(instance);
  ASSERT_FALSE(devices.empty());
  auto physical = std::move(devices.front());
  constexpr auto feature = vkw::PhysicalDevice::feature::geometryShader;
  ASSERT_FALSE(physical.isFeatureSupported(feature));
  expectError<
      vkw::PhysicalDevice::FeatureUnsupported<vkw::PhysicalDevice::feature>>(
      [&] { physical.enableFeature(feature); }, "geometryShader");
}
TEST_F(FakeDispatchTest,
       FailedBufferCreationDoesNotDestroyOrRetainInvalidHandle) {
  auto &core = const_cast<vkw::DeviceCore<1, 0> &>(device->core<1, 0>());
  VkBufferCreateInfo info{.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
                          .size = 64,
                          .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT};
  bufferDestroys = 0;
  destroyBufferOriginal = core.vkDestroyBuffer;
  DispatchOverride destruction(core.vkDestroyBuffer, &destroyBuffer);
  {
    DispatchOverride failure(core.vkCreateBuffer, &failBuffer);
    expectError<vkw::VulkanError>(
        [&] { vkw::vk::Buffer buffer(*device, info); },
        "ERROR_OUT_OF_DEVICE_MEMORY");
  }
  EXPECT_EQ(bufferDestroys, 0u);
  {
    vkw::vk::Buffer valid(*device, info);
  }
  EXPECT_EQ(bufferDestroys, 1u);
}
TEST_F(FakeDispatchTest, FailedCommandAllocationReleasesPoolReference) {
  auto &core = const_cast<vkw::DeviceCore<1, 0> &>(device->core<1, 0>());
  poolDestroys = 0;
  destroyPoolOriginal = core.vkDestroyCommandPool;
  DispatchOverride destruction(core.vkDestroyCommandPool, &destroyPool);
  {
    vkw::CommandPool pool(*device, VK_COMMAND_POOL_CREATE_TRANSIENT_BIT,
                          familyIndex);
    {
      DispatchOverride failure(core.vkAllocateCommandBuffers, &failCommands);
      expectError<vkw::VulkanError>(
          [&] { vkw::PrimaryCommandBuffer commands(pool); },
          "ERROR_OUT_OF_POOL_MEMORY");
    }
    {
      vkw::PrimaryCommandBuffer valid(pool);
    }
  }
  EXPECT_EQ(poolDestroys, 1u);
}
TEST_F(FakeDispatchTest, FailedVmaMapCanRetryWithoutUnmappingFailedStorage) {
  auto &core = const_cast<vkw::InstanceCore<1, 0> &>(instance.core<1, 0>());
  lookupOriginal = core.vkGetDeviceProcAddr;
  mapOriginal = device->core<1, 0>().vkMapMemory;
  unmapOriginal = device->core<1, 0>().vkUnmapMemory;
  mapCalls = unmapCalls = 0;
  DispatchOverride lookup(core.vkGetDeviceProcAddr, &interceptDeviceLookup);
  auto allocator = vkw::DeviceAllocator::createDefault(*device);
  {
    vkw::AllocationCreateInfo memory{.usage = VMA_MEMORY_USAGE_CPU_ONLY,
                                     .requiredFlags =
                                         VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT};
    vkw::Buffer<uint32_t> buffer(*allocator, 16,
                                 VK_BUFFER_USAGE_TRANSFER_DST_BIT, memory);
    ASSERT_TRUE(buffer.mapped().empty());
    failMapping = true;
    expectError<vkw::VulkanError>([&] { buffer.map(); },
                                  "ERROR_MEMORY_MAP_FAILED");
    EXPECT_TRUE(buffer.mapped().empty());
    failMapping = false;
    buffer.map();
    ASSERT_FALSE(buffer.mapped().empty());
    EXPECT_EQ(mapCalls, vkw::ExceptionsDisabled ? 1u : 2u);
    buffer.unmap();
    EXPECT_EQ(unmapCalls, 1u);
    EXPECT_TRUE(buffer.mapped().empty());
  }
  EXPECT_EQ(unmapCalls, 1u);
}
VKAPI_ATTR VkResult VKAPI_CALL failEnd(VkCommandBuffer) {
  return VK_ERROR_DEVICE_LOST;
}
TEST_F(FakeDispatchTest, FailedRecorderEndIsExplicitlyFatal) {
  auto &core = const_cast<vkw::DeviceCore<1, 0> &>(device->core<1, 0>());
  auto allocator = vkw::DeviceAllocator::createDefault(*device);
  RenderTarget target(*device, *allocator);
  vkw::CommandPool pool(*device, 0, familyIndex);
  vkw::PrimaryCommandBuffer primary(pool);
  vkw::SecondaryCommandBuffer secondary(pool);
  DispatchOverride end(core.vkEndCommandBuffer, &failEnd);
  expectFatal([&] { vkw::BufferRecorder recording(primary, 0); },
              "ERROR_DEVICE_LOST");
  expectFatal(
      [&] { vkw::RenderPassRecorder recording(secondary, target.frame); },
      "ERROR_DEVICE_LOST");
}
template <vkw::ImagePixelType P>
struct TestImage : vkw::BasicImage<P, vkw::I2D, vkw::SINGLE> {
  using vkw::BasicImage<P, vkw::I2D, vkw::SINGLE>::BasicImage;
  operator VkImage() const noexcept override { return VK_NULL_HANDLE; }
};
TEST_F(FakeLoaderTest, InvalidPublicBuilderInputHasDefinedErrors) {
  expectError<vkw::LogicError>(
      [] { vkw::RenderPassCreateInfoBuilder builder(0); }, "nonzero");
  vkw::RenderPassCreateInfoBuilder builder(1), other(1);
  auto &subpass = builder.addSubpass();
  auto &foreign = other.addSubpass();
  expectError<vkw::LogicError>([&] { builder.addSubpass(); },
                               "capacity exceeded");
  expectError<vkw::LogicError>(
      [&] { builder.addDependency(&foreign, &subpass, 0, 0, 0, 0, 0); },
      "does not belong");
  expectError<vkw::LogicError>(
      [&] { builder.addDependency(nullptr, nullptr, 0, 0, 0, 0, 0); },
      "at least one");
  expectError<vkw::LogicError>([] { vkw::DescriptorPoolInfo info(0, {}); },
                               "maxSets");
  vkw::DescriptorSetLayoutInfo descriptors;
  expectError<vkw::LogicError>([&] { descriptors.binding(9); },
                               "does not exist");
  expectError<vkw::LogicError>(
      [] { vkw::Library::ExtensionName(static_cast<vkw::ext>(-1)); },
      "extension");
  expectError<vkw::LogicError>(
      [] { vkw::Library::LayerName(static_cast<vkw::layer>(-1)); }, "layer");
  expectError<vkw::LogicError>(
      [] { TestImage<vkw::COLOR> image(VK_FORMAT_R8G8B8A8_UNORM, 0, 2, 1, 1); },
      "dimensions");
  expectError<vkw::LogicError>(
      [] { TestImage<vkw::DEPTH> image(VK_FORMAT_R8G8B8A8_UNORM, 2, 2, 1, 1); },
      "Depth image");
  expectError<vkw::LogicError>(
      [] { TestImage<vkw::COLOR> image(VK_FORMAT_R8G8B8A8_UNORM, 2, 2, 1, 2); },
      "one layer");
}
TEST_F(FakeDispatchTest, InvalidBufferCountsAndBlendIndicesFailBeforeVulkan) {
  auto allocator = vkw::DeviceAllocator::createDefault(*device);
  expectError<vkw::LogicError>(
      [&] {
        vkw::Buffer<uint32_t> b(*allocator, 0, VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                                {});
      },
      "element count");
  expectError<vkw::LogicError>(
      [&] {
        vkw::Buffer<uint64_t> b(*allocator, UINT64_MAX,
                                VK_BUFFER_USAGE_TRANSFER_DST_BIT, {});
      },
      "element count");
  vkw::PipelineLayout layout(*device, vkw::PipelineLayoutInfo{});
  vkw::RenderingFormatInfo formats;
  vkw::GraphicsPipelineCreateInfo info(formats, layout);
  expectError<vkw::LogicError>([&] { info.addBlendState({}, 0); },
                               "out of range");
}
TEST_F(FakeDispatchTest, DeviceInfoCopyMoveRefreshesOwnedViews) {
  auto make = [&] {
    auto physical = std::move(vkw::PhysicalDevice::enumerate(instance).front());
    physical.queueFamilies().begin()->requestQueue();
    return vkw::DeviceInfo(instance, std::move(physical));
  };
  auto source = make();
  auto copy = source;
  EXPECT_NE(copy.info().pQueueCreateInfos, source.info().pQueueCreateInfos);
  EXPECT_NE(copy.info().pQueueCreateInfos[0].pQueuePriorities,
            source.info().pQueueCreateInfos[0].pQueuePriorities);
  EXPECT_NE(copy.info().pEnabledFeatures, source.info().pEnabledFeatures);
  auto moved = std::move(copy);
  source = make();
  EXPECT_EQ(moved.info().queueCreateInfoCount, 1u);
  EXPECT_EQ(moved.info().pQueueCreateInfos[0].pQueuePriorities[0], 0.0f);
}
TEST_F(FakeLoaderTest,
       ValidationHandlesOptionalPayloadAndContainsThrowingCallback) {
  fake.debugUtils = true;
  vkw::Library library(std::make_unique<FakeLoader>());
  vkw::InstanceCreateInfo info;
  info.requestExtension(vkw::ext::EXT_debug_utils);
  info.requestLayer(vkw::layer::KHRONOS_validation);
  vkw::Instance instance(library, info);
  bool called = false;
  VkDebugUtilsMessengerCallbackDataEXT payload{
      .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CALLBACK_DATA_EXT};
  {
    vkw::debug::Validation validation(
        instance, [&](auto, auto, const vkw::debug::Message &message) {
          called = true;
          EXPECT_TRUE(message.name.empty());
          EXPECT_TRUE(message.what.empty());
        });
    EXPECT_EQ(fake.callback(VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT,
                            VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT,
                            &payload, fake.userData),
              VK_FALSE);
    EXPECT_TRUE(called);
  }
  EXPECT_EQ(fake.messengersDestroyed, 1u);
  vkw::debug::Validation validation(instance,
                                    [](auto, auto, const auto &) { throw 7; });
  expectFatal(
      [&] {
        fake.callback(VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT,
                      VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT, &payload,
                      fake.userData);
      },
      "Validation callback threw");
}
class NoImageAllocation final : public vkw::DeviceAllocator {
public:
  using DeviceAllocator::DeviceAllocator;
  vkw::AllocationStatistics getAllocationStatistics() const
      noexcept(vkw::ExceptionsDisabled) override {
    return {};
  }
  vkw::DetailedAllocationStatistics getDetailedAllocationStatistics() const
      noexcept(vkw::ExceptionsDisabled) override {
    return {};
  }
  void onFrame() override {}

private:
  std::pair<VkBuffer, std::unique_ptr<vkw::DeviceAllocationBase>>
  m_allocateBuffer(
      const vkw::AllocationCreateInfo &,
      const VkBufferCreateInfo &) noexcept(vkw::ExceptionsDisabled) override {
    vkw::postError(vkw::LogicError("Unexpected buffer allocation"));
  }
  std::pair<VkImage, std::unique_ptr<vkw::DeviceAllocationBase>>
  m_allocateImage(
      const vkw::AllocationCreateInfo &,
      const VkImageCreateInfo &) noexcept(vkw::ExceptionsDisabled) override {
    vkw::postError(
        vkw::LogicError("Unexpected image allocation before format rejection"));
  }
};
VKAPI_ATTR VkResult VKAPI_CALL rejectLinearFormat(
    VkPhysicalDevice, VkFormat, VkImageType, VkImageTiling, VkImageUsageFlags,
    VkImageCreateFlags, VkImageFormatProperties *out) {
  *out = {};
  return VK_ERROR_FORMAT_NOT_SUPPORTED;
}
TEST_F(FakeDispatchTest, RejectsUnsupportedStagingFormatsBeforeAllocating) {
  auto &core = const_cast<vkw::InstanceCore<1, 0> &>(instance.core<1, 0>());
  DispatchOverride query(core.vkGetPhysicalDeviceImageFormatProperties,
                         &rejectLinearFormat);
  NoImageAllocation allocator(*device);
  expectError<vkw::StagingImageUnsupported>(
      [&] {
        vkw::StagingImage image(allocator, VK_FORMAT_R8G8B8A8_UNORM, 7, 5);
      },
      "Linear staging format is unsupported");
  expectError<vkw::StagingImageUnsupported>(
      [&] {
        vkw::StagingImage image(allocator, VK_FORMAT_G8_B8R8_2PLANE_420_UNORM,
                                8, 8);
      },
      "single-plane");
}
} // namespace
