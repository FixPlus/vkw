#include <gtest/gtest.h>
#include <vkw/HostAllocator.hpp>
#include "../../source/HostAllocation.hpp"
#include <array>
#include <limits>

namespace {
struct FailingStorage {
  static inline bool fail = false;
  static inline unsigned live = 0;
  static void *allocate(size_t size) {
    if (fail) return nullptr;
    auto *p = std::malloc(size);
    if (p) ++live;
    return p;
  }
  static void release(void *p) { --live; std::free(p); }
};
using PrivateAllocation = vkw::__detail::HostAllocation<FailingStorage>;

TEST(HostAllocatorTest, FailurePreservesOriginalAndFreesExactlyOnce) {
  auto *p = static_cast<unsigned char *>(PrivateAllocation::allocate(13, 4096));
  ASSERT_NE(p, nullptr);
  std::memset(p, 0xab, 13);
  FailingStorage::fail = true;
  EXPECT_EQ(PrivateAllocation::reallocate(p, 8192, 4096), nullptr);
  FailingStorage::fail = false;
  EXPECT_EQ(FailingStorage::live, 1u);
  for (size_t i = 0; i < 13; ++i) EXPECT_EQ(p[i], 0xab);
  EXPECT_EQ(PrivateAllocation::reallocate(p, (std::numeric_limits<size_t>::max)(), 64), nullptr);
  EXPECT_EQ(PrivateAllocation::reallocate(p, 80, 3), nullptr);
  EXPECT_EQ(PrivateAllocation::reallocate(p, 0, 64), nullptr);
  EXPECT_EQ(FailingStorage::live, 0u);
  EXPECT_EQ(PrivateAllocation::allocate(0, 64), nullptr);
  EXPECT_EQ(PrivateAllocation::allocate(1, 0), nullptr);
  PrivateAllocation::release(nullptr);
}

TEST(HostAllocatorTest, ExportedReallocationPreservesPrefixAndAlignment) {
  constexpr auto scope = VK_SYSTEM_ALLOCATION_SCOPE_OBJECT;
  for (size_t alignment : {size_t{8}, size_t{64}, size_t{4096}}) {
    auto *p = static_cast<unsigned char *>(vkw_hostRealloc(nullptr, 13, alignment, scope));
    ASSERT_NE(p, nullptr);
    size_t oldSize = 13;
    std::memset(p, 0x5a, oldSize);
    for (size_t size : {size_t{8192}, size_t{7}, size_t{9999}, size_t{17}, size_t{8192}}) {
      auto *next = static_cast<unsigned char *>(vkw_hostRealloc(p, size, alignment, scope));
      ASSERT_NE(next, nullptr);
      EXPECT_EQ(reinterpret_cast<uintptr_t>(next) % alignment, 0u);
      for (size_t i = 0; i < (std::min)(oldSize, size); ++i) EXPECT_EQ(next[i], 0x5a);
      p = next;
      oldSize = size;
      std::memset(p, 0x5a, size);
    }
    EXPECT_EQ(vkw_hostRealloc(p, 0, alignment, scope), nullptr);
  }
  vkw_hostFree(nullptr);
}
} // namespace
