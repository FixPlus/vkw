#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>

namespace vkw::__detail {
struct HostStorage {
  static void *allocate(size_t size) noexcept { return std::malloc(size); }
  static void release(void *memory) noexcept { std::free(memory); }
};

// Private Linux allocation layout. The prefix belongs to the allocation and
// records the original malloc pointer and requested (rather than padded) size.
// Storage is injectable for deterministic failure tests; no public ABI changes.
template <typename Storage = HostStorage> class HostAllocation {
  struct Header {
    void *base;
    size_t size;
  };

public:
  static void *allocate(size_t size, size_t alignment) noexcept {
    if (!size || !alignment || (alignment & (alignment - 1)))
      return nullptr;
    alignment = (std::max)(alignment, alignof(Header));
    const auto overhead = sizeof(Header) + alignment - 1;
    if (overhead < alignment ||
        size > (std::numeric_limits<size_t>::max)() - overhead)
      return nullptr;
    void *base = Storage::allocate(size + overhead);
    if (!base)
      return nullptr;
    auto address = reinterpret_cast<uintptr_t>(base) + sizeof(Header);
    address = (address + alignment - 1) & ~(uintptr_t(alignment) - 1);
    auto *header = reinterpret_cast<Header *>(address) - 1;
    *header = {base, size};
    return reinterpret_cast<void *>(address);
  }

  static void release(void *memory) noexcept {
    if (memory)
      Storage::release((static_cast<Header *>(memory) - 1)->base);
  }

  static void *reallocate(void *original, size_t size,
                          size_t alignment) noexcept {
    if (!size) {
      release(original);
      return nullptr;
    }
    void *replacement = allocate(size, alignment);
    if (!replacement)
      return nullptr; // The original allocation remains owned by the caller.
    if (original) {
      const auto oldSize = (static_cast<Header *>(original) - 1)->size;
      std::memcpy(replacement, original, (std::min)(oldSize, size));
      release(original);
    }
    return replacement;
  }
};
} // namespace vkw::__detail
