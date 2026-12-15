#pragma once

#include <gtest/gtest.h>
#include <vkw/Device.hpp>
#include <memory>
#include <string_view>

class DeviceFixture : public testing::Test {
protected:
  const vkw::Library library;
  const vkw::Instance instance;
  vkw::ApiVersion requestedVersion;
  bool dynamicRendering;

  explicit DeviceFixture(vkw::ApiVersion version = {1, 0, 0}, bool dynamic = false)
      : instance(library, [&] {
          vkw::InstanceCreateInfo info;
          info.requestApiVersion(version);
          return info;
        }()), requestedVersion(version), dynamicRendering(dynamic) {}
  std::unique_ptr<vkw::Device> device;
  uint32_t familyIndex = 0;

  void SetUp() override {
    auto devices = vkw::PhysicalDevice::enumerate(instance);
    ASSERT_FALSE(devices.empty());
#ifdef VKW_TEST_EXPECT_SWIFTSHADER
    ASSERT_EQ(devices.size(), 1u);
    ASSERT_EQ(devices.front().properties().deviceType,
              VK_PHYSICAL_DEVICE_TYPE_CPU);
    ASSERT_NE(std::string_view(devices.front().properties().deviceName)
                  .find("SwiftShader"), std::string_view::npos);
#endif
    auto physical = std::move(devices.front());
    physical.requestApiVersion(requestedVersion);
    if (dynamicRendering) {
      ASSERT_TRUE(physical.isFeatureSupported(vkw::PhysicalDevice::feature_v13::dynamicRendering));
      physical.enableFeature(vkw::PhysicalDevice::feature_v13::dynamicRendering);
    }
    auto families = physical.queueFamilies();
    auto family = std::ranges::find_if(families, [](const auto &candidate) {
      return candidate.queueCount() && candidate.graphics() && candidate.compute();
    });
    ASSERT_NE(family, families.end());
    familyIndex = family->index();
    family->requestQueue();
    device = std::make_unique<vkw::Device>(instance, std::move(physical));
  }
};
