#pragma once
#include <utility>

// Overrides a writable dispatch entry and restores it before device teardown.
template <typename Function> class DispatchOverride {
public:
  DispatchOverride(Function &slot, Function replacement)
      : slot(slot), original(std::exchange(slot, replacement)) {}
  ~DispatchOverride() { slot = original; }
  DispatchOverride(const DispatchOverride &) = delete;
  DispatchOverride &operator=(const DispatchOverride &) = delete;
  Function original;

private:
  Function &slot;
};
