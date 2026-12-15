#pragma once
#include <utility>

// Overrides a writable dispatch entry and restores it before device teardown.
template <typename Function> class DispatchOverride {
public:
  DispatchOverride(Function &slot, Function replacement)
      : original(std::exchange(slot, replacement)), slot(slot) {}
  ~DispatchOverride() { slot = original; }
  DispatchOverride(const DispatchOverride &) = delete;
  DispatchOverride &operator=(const DispatchOverride &) = delete;
  Function original;

private:
  Function &slot;
};
