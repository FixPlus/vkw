#include <gtest/gtest.h>
#include <vkw/ReferenceGuard.hpp>
#include <cstdio>
#include <cstdlib>

namespace {
struct Target : vkw::ReferenceGuard {};
TEST(ReferenceGuardTest, MovesRebindsCopiesAndSelfAssignmentAreBalanced) {
  Target first, second;
  {
    vkw::StrongReference<Target> a(first);
    auto b = std::move(a);
    a = std::move(b); // Destination was moved from.
    b = vkw::StrongReference<Target>(second);
    a = b; // Release the first target; acquire the second.
    a = a;
    a = std::move(a);
    auto copy = a;
    auto moved = std::move(copy);
    copy = moved;
    EXPECT_EQ(&a.get(), &second);
    EXPECT_EQ(&copy.get(), &second);
    EXPECT_EQ(&moved.get(), &second);
    second = second;
    second = std::move(second);
  }
  // Any leaked or negative count terminates here in the guarded configuration.
}
#ifdef VKW_ENABLE_REFERENCE_GUARD
void fatalCallback(const vkw::Error &error) {
  std::fprintf(stderr, "%s", error.what());
  std::fflush(stderr);
  std::_Exit(81);
}
TEST(ReferenceGuardDeathTest, ReferencedTargetDestructionReportsExactCount) {
  EXPECT_EXIT({
    vkw::addIrrecoverableErrorCallback(fatalCallback);
    auto target = std::make_unique<Target>();
    vkw::StrongReference<Target> a(*target);
    auto b = a;
    auto c = std::move(b);
    target.reset();
  }, ::testing::ExitedWithCode(81), "Number of strong references left: 2");
}
TEST(ReferenceGuardDeathTest, ReferencedTargetMovementStillFails) {
  EXPECT_EXIT({
    vkw::addIrrecoverableErrorCallback(fatalCallback);
    Target target;
    vkw::StrongReference<Target> reference(target);
    Target moved(std::move(target));
  }, ::testing::ExitedWithCode(81), "Number of strong references left: 1");
}
#endif
} // namespace
