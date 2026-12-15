#include <gtest/gtest.h>
#include <vkw/Library.hpp>

TEST(LibraryTest, InitializesWithDefaultLoader) {
  const vkw::Library library;

  // Initializing the loader and querying its API version needs no Vulkan device.
  EXPECT_GE(static_cast<uint32_t>(library.instanceAPIVersion()),
            VK_API_VERSION_1_1);
}
