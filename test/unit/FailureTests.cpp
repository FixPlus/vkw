#include "DeviceFixture.hpp"
#include "DispatchOverride.hpp"
#include "MinimalShaders.hpp"
#include "RenderTarget.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <gtest/gtest.h>
#include <string_view>
#include <vkw/Buffer.hpp>
#include <vkw/CommandRecorder.hpp>
#include <vkw/Queue.hpp>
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
TEST_F(FakeDispatchTest, ValidationSyncNegativeControl) {
  if (!ValidationCapture::enabled())
    GTEST_SKIP() << "Isolated validation control only";
  auto allocator = vkw::DeviceAllocator::createDefault(*device);
  vkw::AllocationCreateInfo memory{.usage = VMA_MEMORY_USAGE_AUTO};
  vkw::Buffer<uint32_t> source(*allocator, 4,
                               VK_BUFFER_USAGE_TRANSFER_SRC_BIT |
                                   VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                               memory);
  vkw::Buffer<uint32_t> destination(*allocator, 4,
                                    VK_BUFFER_USAGE_TRANSFER_DST_BIT, memory);
  vkw::CommandPool pool(*device, 0, familyIndex);
  vkw::PrimaryCommandBuffer commands(pool);
  vkw::BufferRecorder recording(commands, 0);
  auto &core = device->core<1, 0>();
  core.vkCmdFillBuffer(commands, source, 0, VK_WHOLE_SIZE, 1);
  VkBufferCopy copy{0, 0, 16};
  // Deliberately omit the transfer-write -> transfer-read dependency.
  core.vkCmdCopyBuffer(commands, source, destination, 1, &copy);
}
TEST_F(FakeDispatchTest, ValidationNegativeControl) {
  if (!ValidationCapture::enabled())
    GTEST_SKIP() << "Isolated validation control only";
  VkBufferCreateInfo info{.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
                          .size = 0,
                          .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT};
  VkBuffer buffer = VK_NULL_HANDLE;
  auto result =
      device->core<1, 0>().vkCreateBuffer(*device, &info, nullptr, &buffer);
  if (result == VK_SUCCESS)
    device->core<1, 0>().vkDestroyBuffer(*device, buffer, nullptr);
  // Deliberately no assertion here: fixture teardown must turn the layer's
  // VUID into a test failure even when the test body itself succeeds.
}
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
TEST_F(FakeDispatchTest, RejectsShaderStageMismatchAndUnsupportedStage) {
  auto module = minimalShader(VK_SHADER_STAGE_VERTEX_BIT);
  expectError<vkw::BadShaderModule>(
      [&] { vkw::FragmentShader shader(*device, module); },
      "shader stage mismatch");
  expectError<vkw::LogicError>(
      [&] {
        vkw::ShaderBase shader(*device, module, VK_SHADER_STAGE_GEOMETRY_BIT);
      },
      "Only vertex, fragment and compute");
}
unsigned passBegins = 0, passEnds = 0;
VKAPI_ATTR void VKAPI_CALL capturePassBegin(VkCommandBuffer,
                                            const VkRenderPassBeginInfo *,
                                            VkSubpassContents) {
  ++passBegins;
}
VKAPI_ATTR void VKAPI_CALL capturePassEnd(VkCommandBuffer) { ++passEnds; }
TEST_F(FakeDispatchTest, RejectsImplicitSubpassSelectionBeforeRecording) {
  auto allocator = vkw::DeviceAllocator::createDefault(*device);
  RenderTarget target(*device, *allocator);
  vkw::RenderPassCreateInfoBuilder builder(2);
  auto color = builder.addAttachment(
      VK_FORMAT_R8G8B8A8_UNORM, VK_SAMPLE_COUNT_1_BIT,
      VK_ATTACHMENT_LOAD_OP_DONT_CARE, VK_ATTACHMENT_STORE_OP_STORE,
      VK_ATTACHMENT_LOAD_OP_DONT_CARE, VK_ATTACHMENT_STORE_OP_DONT_CARE,
      VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
  auto &first = builder.addSubpass();
  first.addColorAttachment(color, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
  auto &second = builder.addSubpass();
  second.addColorAttachment(color, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
  builder.addDependency(
      &first, &second, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
      VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
      VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
      VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_DEPENDENCY_BY_REGION_BIT);
  vkw::RenderPass pass(*device, vkw::RenderPassCreateInfo(std::move(builder)));
  ASSERT_EQ(pass.subpassCount(), 2u);
  vkw::FrameBufferInfo frameInfo(pass, 2, 2);
  frameInfo.addAttachment(target.view);
  vkw::FrameBuffer frame(frameInfo);
  vkw::PipelineLayout layout(*device, vkw::PipelineLayoutInfo{});
  expectError<vkw::LogicError>(
      [&] { vkw::GraphicsPipelineCreateInfo info(pass, layout); },
      "exactly one");
  vkw::CommandPool pool(*device, VK_COMMAND_POOL_CREATE_TRANSIENT_BIT,
                        familyIndex);
  vkw::PrimaryCommandBuffer primary(pool);
  vkw::SecondaryCommandBuffer secondary(pool);
  auto &core = const_cast<vkw::DeviceCore<1, 0> &>(device->core<1, 0>());
  DispatchOverride begin(core.vkCmdBeginRenderPass, &capturePassBegin);
  DispatchOverride end(core.vkCmdEndRenderPass, &capturePassEnd);
  passBegins = passEnds = 0;
  {
    vkw::BufferRecorder recording(primary, 0);
    expectError<vkw::LogicError>(
        [&] {
          auto scope =
              recording.beginRenderPass(frame, frame.getFullRenderArea());
        },
        "exactly one");
  }
  expectError<vkw::LogicError>(
      [&] { vkw::RenderPassRecorder scope(secondary, frame); }, "exactly one");
  EXPECT_EQ(passBegins, 0u);
  EXPECT_EQ(passEnds, 0u);
}
TEST_F(FakeDispatchTest, RejectsViewportAndMultiviewSubstitution) {
  auto allocator = vkw::DeviceAllocator::createDefault(*device);
  RenderTarget target(*device, *allocator);
  vkw::CommandPool pool(*device, VK_COMMAND_POOL_CREATE_TRANSIENT_BIT,
                        familyIndex);
  vkw::SecondaryCommandBuffer secondary(pool);
  {
    vkw::RenderPassRecorder recording(secondary, target.frame);
    const VkViewport viewports[] = {{0, 0, 2, 2, 0, 1}, {0, 0, 2, 2, 0, 1}};
    const VkRect2D scissors[] = {{{0, 0}, {2, 2}}, {{0, 0}, {2, 2}}};
    expectError<vkw::LogicError>([&] { recording.setViewports(viewports); },
                                 "one viewport");
    expectError<vkw::LogicError>(
        [&] { recording.setViewports({viewports, 1}, 1); }, "index zero");
    expectError<vkw::LogicError>([&] { recording.setViewports({}); },
                                 "one viewport");
    expectError<vkw::LogicError>([&] { recording.setScissors(scissors); },
                                 "one scissor");
    expectError<vkw::LogicError>(
        [&] { recording.setScissors({scissors, 1}, 1); }, "index zero");
    recording.setViewports({viewports, 1});
    recording.setScissors({scissors, 1});
  }
  vkw::RenderingFormatInfo formats;
  expectError<vkw::LogicError>(
      [&] { formats.addColorAttachment(VK_FORMAT_R8G8B8A8_UNORM, true); },
      "Multiview");
  EXPECT_EQ(formats.numColorAttachments(), 0u);
  EXPECT_EQ(formats.get().viewMask, 0u);
  vkw::RenderingInfo info;
  expectError<vkw::LogicError>([&] { info.addColorAttachment({}, true); },
                               "Multiview");
  expectError<vkw::LogicError>(
      [&] {
        info.setFlags(VK_RENDERING_CONTENTS_SECONDARY_COMMAND_BUFFERS_BIT);
      },
      "flags");
  EXPECT_EQ(info.get().viewMask, 0u);
  EXPECT_EQ(info.get().colorAttachmentCount, 0u);
  EXPECT_EQ(info.get().flags, 0u);
}
class FeatureLimitsTest : public DeviceFixture {
public:
  FeatureLimitsTest() : DeviceFixture({1, 3, 0}) {}
};
TEST_F(FeatureLimitsTest, RejectsDynamicRenderingWithoutEnabledFeature) {
  vkw::CommandPool pool(*device, VK_COMMAND_POOL_CREATE_TRANSIENT_BIT,
                        familyIndex);
  vkw::PrimaryCommandBuffer primary(pool);
  vkw::RenderingInfo info;
  {
    vkw::BufferRecorder recording(primary, 0);
    expectError<vkw::LogicError>(
        [&] { auto pass = recording.beginRenderPass(info); },
        "enabled dynamicRendering feature");
  }
  vkw::PipelineLayout layout(*device, vkw::PipelineLayoutInfo{});
  vkw::RenderingFormatInfo formats;
  vkw::GraphicsPipelineCreateInfo pipelineInfo(formats, layout);
  expectError<vkw::LogicError>(
      [&] { vkw::GraphicsPipeline pipeline(*device, pipelineInfo); },
      "enabled dynamicRendering feature");
}
TEST_F(FakeDispatchTest, RejectsDeviceVersionAboveApplicationVersion) {
  auto physical = vkw::PhysicalDevice::enumerate(instance).front();
  ASSERT_GE(physical.supportedApiVersion(), vkw::ApiVersion(1, 1, 0));
  expectError<vkw::ApiVersionUnsupported>(
      [&] { physical.requestApiVersion({1, 1, 0}); }, "instance API version");
}
TEST_F(FeatureLimitsTest,
       SelectsExactAggregateVersionsAndPreservesFeatureFloor) {
  auto physical = vkw::PhysicalDevice::enumerate(instance).front();
  physical.requestApiVersion({1, 1, 0});
  EXPECT_EQ(physical.prepareNext(), nullptr);
  expectError<vkw::LogicError>(
      [&] {
        physical.enableFeature(
            vkw::PhysicalDevice::feature_v11::shaderDrawParameters);
      },
      "Vulkan 1.2 aggregate");
  expectError<vkw::LogicError>(
      [&] {
        physical.enableFeature(
            vkw::PhysicalDevice::feature_v13::dynamicRendering);
      },
      "API 1.3");
  physical.requestApiVersion({1, 2, 0});
  auto *chain =
      static_cast<VkPhysicalDeviceVulkan11Features *>(physical.prepareNext());
  ASSERT_NE(chain, nullptr);
  EXPECT_EQ(chain->sType,
            VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES);
  EXPECT_EQ(chain->pNext, nullptr);
  physical.requestApiVersion({1, 3, 0});
  ASSERT_TRUE(physical.isFeatureSupported(
      vkw::PhysicalDevice::feature_v13::dynamicRendering));
  physical.enableFeature(vkw::PhysicalDevice::feature_v13::dynamicRendering);
  chain =
      static_cast<VkPhysicalDeviceVulkan11Features *>(physical.prepareNext());
  auto *v13 = static_cast<VkPhysicalDeviceVulkan13Features *>(chain->pNext);
  ASSERT_NE(v13, nullptr);
  EXPECT_EQ(v13->sType, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES);
  EXPECT_EQ(v13->dynamicRendering, VK_TRUE);
  EXPECT_EQ(v13->pNext, nullptr);
  auto copy = physical;
  auto *copied =
      static_cast<VkPhysicalDeviceVulkan11Features *>(copy.prepareNext());
  EXPECT_NE(copied, chain);
  EXPECT_NE(copied->pNext, chain->pNext);
  expectError<vkw::LogicError>([&] { physical.requestApiVersion({1, 2, 0}); },
                               "below an enabled typed feature");
}
unsigned featureQueryCalls = 0;
std::vector<VkStructureType> queriedFeatureRecords;
VKAPI_ATTR void VKAPI_CALL
noExtendedFeatures(VkPhysicalDevice, VkPhysicalDeviceFeatures2 *features) {
  ++featureQueryCalls;
  for (auto *node = static_cast<VkBaseOutStructure *>(features->pNext); node;
       node = node->pNext) {
    queriedFeatureRecords.push_back(node->sType);
    if (node->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES) {
      auto &record =
          *reinterpret_cast<VkPhysicalDeviceVulkan11Features *>(node);
      auto *next = record.pNext;
      record = {};
      record.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES;
      record.pNext = next;
    } else if (node->sType ==
               VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES) {
      auto &record =
          *reinterpret_cast<VkPhysicalDeviceVulkan13Features *>(node);
      auto *next = record.pNext;
      record = {};
      record.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
      record.pNext = next;
    } else
      ADD_FAILURE() << "Unexpected feature record";
  }
}
VKAPI_ATTR void VKAPI_CALL supportDrawParameters(
    VkPhysicalDevice device, VkPhysicalDeviceFeatures2 *features) {
  noExtendedFeatures(device, features);
  for (auto *node = static_cast<VkBaseOutStructure *>(features->pNext); node;
       node = node->pNext)
    if (node->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES)
      reinterpret_cast<VkPhysicalDeviceVulkan11Features *>(node)
          ->shaderDrawParameters = VK_TRUE;
}
TEST_F(FeatureLimitsTest,
       EnablesSupportedVulkan11RecordAndPreservesItsVersionFloor) {
  auto &core = const_cast<vkw::InstanceCore<1, 1> &>(instance.core<1, 1>());
  DispatchOverride query(core.vkGetPhysicalDeviceFeatures2,
                         &supportDrawParameters);
  auto physical = vkw::PhysicalDevice::enumerate(instance).front();
  physical.requestApiVersion({1, 2, 0});
  ASSERT_TRUE(physical.isFeatureSupported(
      vkw::PhysicalDevice::feature_v11::shaderDrawParameters));
  physical.enableFeature(
      vkw::PhysicalDevice::feature_v11::shaderDrawParameters);
  auto *chain =
      static_cast<VkPhysicalDeviceVulkan11Features *>(physical.prepareNext());
  EXPECT_EQ(chain->shaderDrawParameters, VK_TRUE);
  EXPECT_EQ(chain->pNext, nullptr);
  expectError<vkw::LogicError>([&] { physical.requestApiVersion({1, 1, 0}); },
                               "below an enabled typed feature");
}
TEST_F(FeatureLimitsTest, ReportsUnavailableTypedCapabilitiesByName) {
  auto &core = const_cast<vkw::InstanceCore<1, 1> &>(instance.core<1, 1>());
  DispatchOverride query(core.vkGetPhysicalDeviceFeatures2,
                         &noExtendedFeatures);
  featureQueryCalls = 0;
  auto physical = vkw::PhysicalDevice::enumerate(instance).front();
  physical.requestApiVersion({1, 3, 0});
  EXPECT_EQ(featureQueryCalls, 1u);
  EXPECT_FALSE(physical.isFeatureSupported(
      vkw::PhysicalDevice::feature_v11::shaderDrawParameters));
  EXPECT_FALSE(physical.isFeatureSupported(
      vkw::PhysicalDevice::feature_v13::dynamicRendering));
  expectError<vkw::PhysicalDevice::FeatureUnsupported<
      vkw::PhysicalDevice::feature_v11>>(
      [&] {
        physical.enableFeature(
            vkw::PhysicalDevice::feature_v11::shaderDrawParameters);
      },
      "shaderDrawParameters");
  expectError<vkw::PhysicalDevice::FeatureUnsupported<
      vkw::PhysicalDevice::feature_v13>>(
      [&] {
        physical.enableFeature(
            vkw::PhysicalDevice::feature_v13::dynamicRendering);
      },
      "dynamicRendering");
}
PFN_vkGetPhysicalDeviceProperties propertiesOriginal;
uint32_t reportedApiVersion = VK_API_VERSION_1_1;
VKAPI_ATTR void VKAPI_CALL reportApi11(VkPhysicalDevice device,
                                       VkPhysicalDeviceProperties *out) {
  propertiesOriginal(device, out);
  out->apiVersion = reportedApiVersion;
}
TEST_F(FeatureLimitsTest, DoesNotQueryNewAggregatesOnOlderPhysicalDevices) {
  auto &core = const_cast<vkw::InstanceCore<1, 0> &>(instance.core<1, 0>());
  auto &core11 = const_cast<vkw::InstanceCore<1, 1> &>(instance.core<1, 1>());
  propertiesOriginal = core.vkGetPhysicalDeviceProperties;
  DispatchOverride properties(core.vkGetPhysicalDeviceProperties, &reportApi11);
  DispatchOverride query(core11.vkGetPhysicalDeviceFeatures2,
                         &noExtendedFeatures);
  for (auto version : {VK_API_VERSION_1_1, VK_API_VERSION_1_2}) {
    reportedApiVersion = version;
    featureQueryCalls = 0;
    queriedFeatureRecords.clear();
    auto physical = vkw::PhysicalDevice::enumerate(instance).front();
    EXPECT_EQ(physical.supportedApiVersion(), vkw::ApiVersion(version));
    if (version == VK_API_VERSION_1_1) {
      EXPECT_EQ(featureQueryCalls, 0u);
      EXPECT_TRUE(queriedFeatureRecords.empty());
    } else {
      EXPECT_EQ(featureQueryCalls, 1u);
      EXPECT_EQ(queriedFeatureRecords,
                (std::vector<VkStructureType>{
                    VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES}));
    }
    EXPECT_FALSE(physical.isFeatureSupported(
        vkw::PhysicalDevice::feature_v13::dynamicRendering));
    physical.requestApiVersion(vkw::ApiVersion(version));
    if (version == VK_API_VERSION_1_1)
      EXPECT_EQ(physical.prepareNext(), nullptr);
    else
      ASSERT_EQ(static_cast<VkPhysicalDeviceVulkan11Features *>(
                    physical.prepareNext())
                    ->pNext,
                nullptr);
  }
}
TEST_F(FakeDispatchTest, RejectsInvalidSampleStateInsteadOfDroppingItsMask) {
  vkw::PipelineLayout layout(*device, vkw::PipelineLayoutInfo{});
  vkw::RenderingFormatInfo formats;
  vkw::GraphicsPipelineCreateInfo info(formats, layout);
  expectError<vkw::LogicError>(
      [&] {
        info.enableMultisampling(static_cast<VkSampleCountFlagBits>(3), false,
                                 false);
      },
      "Invalid rasterization sample count");
  info.enableMultisampling(VK_SAMPLE_COUNT_64_BIT, false, false);
  VkSampleMask mask[] = {0x12345678, 0x76543210};
  info.setSampleMask(mask);
  info.enableMultisampling(VK_SAMPLE_COUNT_4_BIT, false, false);
  expectError<vkw::LogicError>(
      [&] { (void)static_cast<VkGraphicsPipelineCreateInfo>(info); },
      "Stored sample mask");
  expectError<vkw::LogicError>([&] { info.enableSampleRateShading(-0.1f); },
                               "between zero and one");
  expectError<vkw::LogicError>([&] { info.enableSampleRateShading(0.5f); },
                               "sampleRateShading feature is not enabled");
}
TEST_F(FeatureLimitsTest, RejectsInvalidTypedFeatureIdentifiers) {
  auto physical = vkw::PhysicalDevice::enumerate(instance).front();
  physical.requestApiVersion({1, 3, 0});
  expectError<vkw::LogicError>(
      [&] {
        physical.enableFeature(static_cast<vkw::PhysicalDevice::feature>(-1));
      },
      "Invalid feature identifier");
  expectError<vkw::LogicError>(
      [&] {
        physical.enableFeature(
            static_cast<vkw::PhysicalDevice::feature_v11>(-1));
      },
      "Invalid feature identifier");
  expectError<vkw::LogicError>(
      [&] {
        physical.enableFeature(
            static_cast<vkw::PhysicalDevice::feature_v13>(-1));
      },
      "Invalid feature identifier");
}
} // namespace
// R31/R32/R33 controlled dispatch regressions. None requires a display.
namespace {
VkResult queryResult = VK_SUCCESS;
uint32_t queryCalls;
VKAPI_ATTR VkResult VKAPI_CALL captureQuery(VkDevice, VkQueryPool,
                                            uint32_t first, uint32_t count,
                                            size_t capacity, void *,
                                            VkDeviceSize stride,
                                            VkQueryResultFlags flags) {
  ++queryCalls;
  EXPECT_EQ(first, 0u);
  EXPECT_EQ(count, 2u);
  EXPECT_EQ(capacity, stride * 3);
  EXPECT_EQ(stride, (flags & VK_QUERY_RESULT_64_BIT) ? 8u : 4u);
  EXPECT_EQ(flags, VK_QUERY_RESULT_WAIT_BIT |
                       (stride == 8 ? VK_QUERY_RESULT_64_BIT : 0));
  return queryResult;
}
TEST_F(FakeDispatchTest, QueryResultsForwardShapeAndReportErrorsForBothWidths) {
  vkw::OcclusionQuery query(*device, 2);
  auto &core = const_cast<vkw::DeviceCore<1, 0> &>(device->core<1, 0>());
  DispatchOverride hook(core.vkGetQueryPoolResults, &captureQuery);
  std::array<uint32_t, 3> narrow{11, 12, 13};
  std::array<uint64_t, 3> wide{21, 22, 23};
  queryResult = VK_SUCCESS;
  queryCalls = 0;
  query.getResults(narrow);
  query.getResults(wide);
  EXPECT_EQ(queryCalls, 2u);
  query.getResults(std::span<uint32_t>{});
  query.getResults(std::span<uint64_t>{});
  EXPECT_EQ(queryCalls, 2u);
  for (auto result : {VK_ERROR_DEVICE_LOST, VK_NOT_READY}) {
    queryResult = result;
#ifdef VKW_ENABLE_EXCEPTIONS
    auto check = [&](auto &output) {
      try {
        query.getResults(output);
        FAIL() << "Expected VulkanError";
      } catch (const vkw::VulkanError &error) {
        EXPECT_EQ(error.result(), result);
      }
    };
    check(narrow);
    check(wide);
#else
    const char *diagnostic =
        result == VK_NOT_READY ? "NOT_READY" : "ERROR_DEVICE_LOST";
    expectError<vkw::VulkanError>([&] { query.getResults(narrow); },
                                  diagnostic);
    expectError<vkw::VulkanError>([&] { query.getResults(wide); }, diagnostic);
#endif
  }
  EXPECT_EQ(narrow[0], 11u);
  EXPECT_EQ(wide[0], 21u);
}
TEST_F(FakeDispatchTest, RejectsInvalidDynamicBindingsAndElements) {
  const std::array bindings{
      vkw::DescriptorSetLayoutBinding(4,
                                      VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC,
                                      VK_SHADER_STAGE_COMPUTE_BIT, 2),
      vkw::DescriptorSetLayoutBinding(1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                                      VK_SHADER_STAGE_COMPUTE_BIT)};
  vkw::DescriptorSetLayout layout(*device, bindings);
  const std::array sizes{
      VkDescriptorPoolSize{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC, 2},
      VkDescriptorPoolSize{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1}};
  vkw::DescriptorPool pool(*device, 1, sizes,
                           VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT);
  vkw::DescriptorSet set(pool, layout);
  expectError<vkw::LogicError>([&] { set.setDynamicOffset(4, 16, 2); },
                               "binding/array element");
  expectError<vkw::LogicError>([&] { set.setDynamicOffset(1, 16); },
                               "binding/array element");
  expectError<vkw::LogicError>([&] { set.setDynamicOffset(7, 16); },
                               "binding/array element");
}
uintptr_t nextChain;
uint32_t acquiredImage;
unsigned destroyedChains;
VKAPI_ATTR VkResult VKAPI_CALL createChain(VkDevice,
                                           const VkSwapchainCreateInfoKHR *,
                                           const VkAllocationCallbacks *,
                                           VkSwapchainKHR *out) {
  *out = reinterpret_cast<VkSwapchainKHR>(++nextChain);
  return VK_SUCCESS;
}
VKAPI_ATTR void VKAPI_CALL destroyChain(VkDevice, VkSwapchainKHR,
                                        const VkAllocationCallbacks *) {
  ++destroyedChains;
}
VKAPI_ATTR VkResult VKAPI_CALL chainImages(VkDevice, VkSwapchainKHR,
                                           uint32_t *count, VkImage *images) {
  *count = 2;
  if (images) {
    images[0] = reinterpret_cast<VkImage>(uintptr_t{10});
    images[1] = reinterpret_cast<VkImage>(uintptr_t{11});
  }
  return VK_SUCCESS;
}
VKAPI_ATTR VkResult VKAPI_CALL acquireImage(VkDevice, VkSwapchainKHR, uint64_t,
                                            VkSemaphore, VkFence,
                                            uint32_t *index) {
  *index = acquiredImage;
  return VK_SUCCESS;
}
VKAPI_ATTR VkResult VKAPI_CALL presentChain(VkQueue, const VkPresentInfoKHR *) {
  return VK_SUCCESS;
}
PFN_vkGetDeviceProcAddr presentationLookup;
VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL presentationAddress(VkDevice device,
                                                             const char *name) {
#define PRESENT_ENTRY(symbol, function)                                        \
  if (std::strcmp(name, symbol) == 0)                                          \
  return reinterpret_cast<PFN_vkVoidFunction>(&function)
  PRESENT_ENTRY("vkCreateSwapchainKHR", createChain);
  PRESENT_ENTRY("vkDestroySwapchainKHR", destroyChain);
  PRESENT_ENTRY("vkGetSwapchainImagesKHR", chainImages);
  PRESENT_ENTRY("vkAcquireNextImageKHR", acquireImage);
  PRESENT_ENTRY("vkQueuePresentKHR", presentChain);
#undef PRESENT_ENTRY
  return presentationLookup(device, name);
}
TEST_F(FakeDispatchTest, PresentationBuildersOwnArraysAndRetainBorrowedChains) {
  // Only metadata and extension dispatch are faked; no WSI driver operation is
  // called. This verifies builders, not presentation/display integration.
  auto &physical = const_cast<vkw::PhysicalDevice &>(device->physicalDevice());
  ASSERT_TRUE(physical.extensionSupported(vkw::ext::KHR_swapchain));
  physical.enableExtension(vkw::ext::KHR_swapchain);
  auto &core = const_cast<vkw::InstanceCore<1, 0> &>(instance.core<1, 0>());
  presentationLookup = core.vkGetDeviceProcAddr;
  DispatchOverride lookup(core.vkGetDeviceProcAddr, &presentationAddress);
  VkSwapchainCreateInfoKHR info{
      .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
      .imageFormat = VK_FORMAT_R8G8B8A8_UNORM,
      .imageExtent = {8, 8},
      .imageArrayLayers = 1,
      .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT};
  nextChain = 100;
  destroyedChains = 0;
  vkw::SwapChain a(*device, info), b(*device, info);
  vkw::Semaphore wait(*device);
  expectError<vkw::LogicError>([&] { vkw::PresentInfo unacquired(a); },
                               "No image has been acquired");
  std::array<std::reference_wrapper<vkw::SwapChain>, 0> empty;
  std::array waits{std::ref(wait)};
  expectError<vkw::LogicError>([&] { vkw::PresentInfo noChains(empty, waits); },
                               "at least one swapchain");
  acquiredImage = 0;
  a.acquireNextImage(wait);
  acquiredImage = 1;
  b.acquireNextImage(wait);
  auto check = [&](const vkw::PresentInfo &builder, uint32_t firstImage = 0) {
    const VkPresentInfoKHR raw = builder;
    EXPECT_EQ(raw.sType, VK_STRUCTURE_TYPE_PRESENT_INFO_KHR);
    ASSERT_EQ(raw.swapchainCount, 2u);
    ASSERT_EQ(raw.waitSemaphoreCount, 1u);
    EXPECT_EQ(raw.pSwapchains[0], static_cast<VkSwapchainKHR>(a));
    EXPECT_EQ(raw.pSwapchains[1], static_cast<VkSwapchainKHR>(b));
    EXPECT_EQ(raw.pImageIndices[0], firstImage);
    EXPECT_EQ(raw.pImageIndices[1], 1u);
    EXPECT_EQ(raw.pWaitSemaphores[0], static_cast<VkSemaphore>(wait));
  };
  auto original = [&] {
    std::array chains{std::ref(a), std::ref(b)};
    return vkw::PresentInfo(chains, waits);
  }();
  check(original);
  auto copy = original;
  EXPECT_NE(static_cast<VkPresentInfoKHR>(copy).pImageIndices,
            static_cast<VkPresentInfoKHR>(original).pImageIndices);
  vkw::PresentInfo single(a, wait);
  EXPECT_EQ(static_cast<VkPresentInfoKHR>(single).swapchainCount, 1u);
  vkw::PresentInfo singleWaits(a, waits);
  vkw::PresentInfo noWaits(a);
  EXPECT_EQ(static_cast<VkPresentInfoKHR>(noWaits).waitSemaphoreCount, 0u);
  original = single;
  check(copy);
  auto moved = std::move(copy);
  check(moved);
  single = moved;
  check(single);
  copy = std::move(single);
  check(copy);
  acquiredImage = 1;
  a.acquireNextImage(wait);
  copy.updateImages();
  check(copy, 1);
  moved.updateImages();
  check(moved, 1);
  copy = copy;
  check(copy, 1);
}
} // namespace
