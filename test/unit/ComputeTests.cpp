#include <gtest/gtest.h>
#include "../workflows/Compute.hpp"
#include "DeviceFixture.hpp"

namespace {
using ComputeTest = DeviceFixture;
TEST_F(ComputeTest, ExecutesDefaultAndTwoTemporarySpecializations) {
  std::vector<uint32_t> input(64);
  for (uint32_t i = 0; i < input.size(); ++i) input[i] = i * i + 17;
  std::array<std::optional<std::pair<uint32_t, uint32_t>>, 3> modes{
      std::nullopt, std::pair{5u, 11u}, std::pair{9u, 2u}};
  uint32_t previous = 0;
  for (auto mode : modes) {
    auto expected = mode.value_or(std::pair{3u, 7u});
    auto output = vkw::workflows::compute(*device, familyIndex, input, mode);
    ASSERT_EQ(output.size(), input.size());
    for (size_t i = 0; i < input.size(); ++i)
      EXPECT_EQ(output[i], input[i] * expected.first + expected.second) << i;
    EXPECT_NE(output[0], previous);
    previous = output[0];
  }
}
} // namespace
