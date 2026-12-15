#ifndef VKWRAPPER_REFERENCEGUARD_HPP
#define VKWRAPPER_REFERENCEGUARD_HPP

#include <vkw/Exception.hpp>

#include <atomic>
#include <functional>
#include <utility>

namespace vkw {

class ReferenceGuardError final : public Error {
public:
  explicit ReferenceGuardError(unsigned strongReferenceLeft)
      : Error(std::string("Number of strong references left: ")
                  .append(std::to_string(strongReferenceLeft))) {};
  std::string_view codeString() const noexcept override {
    return "Reference guard error";
  }
};

/**
 *
 * @class ReferenceGuard
 * Implements intrusive reference counter.
 * It is intended to use whenever instances of your class are
 * referenced somewhere else and those references are stored for
 * prolonged period of program runtime. Reference Guard will check
 * if such references still exists when referenced instance is
 * about to be moved or deleted. If reference counter is non-zero
 * all those pending references will eventually dangle if move or
 * destruction occur. To prevent this, Reference Guard will issue
 * irrecoverable error. Exception handling cannot be used here,
 * because throwing is not allowed in move ctors/assignments or
 * destructors.
 *
 * Apart from shared pointer this class do not enforce or implements
 * any ownership mechanisms and it's sole purpose is to check for
 * dangling references.
 *
 * @macro VKW_ENABLE_REFERENCE_GUARD
 * is used to enable reference counting. When disabled,
 * count diagnostics are disabled. StrongReference<> still stores its borrowed
 * target; disabling checks does not change lifetime requirements.
 *
 */
#ifdef VKW_ENABLE_REFERENCE_GUARD
class ReferenceGuardImpl {
public:
  ReferenceGuardImpl() = default;

  ReferenceGuardImpl(ReferenceGuardImpl const &another) {
    // Here we don't need to check anything
  }

  ReferenceGuardImpl(ReferenceGuardImpl &&another) noexcept {
    another.m_check_ref_count();
  }

  ReferenceGuardImpl &operator=(ReferenceGuardImpl &&another) noexcept {
    if (this == &another)
      return *this;
    another.m_check_ref_count();
    m_check_ref_count();
    return *this;
  }

  ReferenceGuardImpl &operator=(ReferenceGuardImpl const &another) {
    if (this == &another)
      return *this;
    m_check_ref_count();
    return *this;
  }

  virtual ~ReferenceGuardImpl() { m_check_ref_count(); }

private:
  friend class RefGuardInterface;
  void add_reference() const { m_ref_count++; }

  void remove_reference() const { m_ref_count--; }
  void m_check_ref_count() {
    if (m_ref_count != 0) {
      irrecoverableError(ReferenceGuardError(m_ref_count.load()));
    }
  }
  mutable std::atomic<int> m_ref_count = 0;
};

class RefGuardInterface final {
public:
  static void add_reference(const ReferenceGuardImpl &rg) {
    rg.add_reference();
  }

  static void remove_reference(const ReferenceGuardImpl &rg) {
    rg.remove_reference();
  }
};

class ReferenceGuard : virtual public ReferenceGuardImpl {
public:
  ReferenceGuard() = default;
  ReferenceGuard(const ReferenceGuard &) = default;
  ReferenceGuard(ReferenceGuard &&another) noexcept
      : ReferenceGuardImpl(std::move(another)) {}
  ReferenceGuard &operator=(const ReferenceGuard &another) {
    ReferenceGuardImpl::operator=(another);
    return *this;
  }
  ReferenceGuard &operator=(ReferenceGuard &&another) noexcept {
    ReferenceGuardImpl::operator=(std::move(another));
    return *this;
  }
};

#else
class ReferenceGuard {
public:
  virtual ~ReferenceGuard() = default;
};
#endif
/**
 *
 *
 * @class StrongReference
 * Provides a mechanism of storing long-life references
 * to object with reference checker enabled.
 *
 * @parameter T
 * specifies a class for which reference should be constructed.
 * T must be derived from ReferenceGuard class to be able
 * to have StrongReference<T> instances.
 *
 * @parameter TBase
 * Must be some base class for T, which is strictly derived from
 * single ReferenceGuard base class. It is used to invoke methods
 * of ReferenceGuard. It is defaulted to be T itself. However,
 * there are cases where T can have multiple ReferenceGuarded bases,
 * in such case invoking it's methods is impossible due to
 * ambiguity and TBase must be provided to resolve it.
 *
 * @parameter U
 * U must be derived from T and U& must be implicitly
 * convertible to T&.
 *
 */
#ifdef VKW_ENABLE_REFERENCE_GUARD
template <typename T, typename TBase = T>
  requires std::derived_from<TBase, ReferenceGuard> and
           std::is_base_of_v<TBase, T>
class StrongReference final : public std::reference_wrapper<T> {
public:
  template <class U>
    requires std::derived_from<U, T>
  StrongReference(U &object) : std::reference_wrapper<T>{object} {
    RefGuardInterface::add_reference(static_cast<TBase &>(object));
  }

  StrongReference(StrongReference &&another) noexcept
      : std::reference_wrapper<T>(another),
        m_moved_out(std::exchange(another.m_moved_out, true)) {}

  StrongReference(StrongReference const &another)
      : std::reference_wrapper<T>(another), m_moved_out(another.m_moved_out) {
    if (!m_moved_out)
      RefGuardInterface::add_reference(
          static_cast<TBase &>(std::reference_wrapper<T>::get()));
  }

  StrongReference &operator=(StrongReference &&another) noexcept {
    if (this == &another)
      return *this;
    if (!m_moved_out)
      RefGuardInterface::remove_reference(
          static_cast<TBase &>(std::reference_wrapper<T>::get()));
    static_cast<std::reference_wrapper<T> &>(*this) = another;
    m_moved_out = std::exchange(another.m_moved_out, true);
    return *this;
  }

  StrongReference &operator=(StrongReference const &another) {
    if (this == &another)
      return *this;
    StrongReference tmp{another};
    *this = std::move(tmp);
    return *this;
  }

  ~StrongReference() {
    if (m_moved_out)
      return;
    RefGuardInterface::remove_reference(
        static_cast<TBase &>(std::reference_wrapper<T>::get()));
  }

private:
  // A moved-from reference is inactive. It may be destroyed or reassigned;
  // copying/moving it preserves inactivity. Do not dereference it until
  // rebound.
  bool m_moved_out = false;
};
#else

template <typename T, typename TBase = T>
  requires std::derived_from<TBase, ReferenceGuard> and
           std::is_base_of_v<TBase, T>
class StrongReference final : public std::reference_wrapper<T> {
public:
  template <class U>
    requires std::derived_from<U, T>
  StrongReference(U &object) : std::reference_wrapper<T>{object} {}
};

#endif
} // namespace vkw
#endif // VKWRAPPER_REFERENCEGUARD_HPP
