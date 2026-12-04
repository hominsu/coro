#ifndef CORO_UTILS_SLOT_H
#define CORO_UTILS_SLOT_H

#include <concepts>
#include <functional>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>

#include "aligned_storage.h"
#include "coro/defs.h"
#include "coro/type_traits.h"
#include "scoped_guard.h"

namespace coro::utils {

namespace _slot {

template <typename T>
concept object = std::is_object_v<T>;

template <typename F, typename R, typename... Args>
concept invocable_r_exactly = requires(F&& f, Args&&... args) {
  {
    std::invoke(std::forward<F>(f), std::forward<Args>(args)...)
  } -> std::same_as<R>;
};

}  // namespace _slot

template <typename T, bool aligned = false>
class slot;

template <_slot::object T>
class slot<T, false> {
  static_assert(std::is_nothrow_destructible_v<T>);

 public:
  slot() noexcept {}
  ~slot() {}

  slot(const slot&) = delete;
  slot& operator=(const slot&) = delete;
  slot(slot&&) = delete;
  slot& operator=(slot&&) = delete;

  template <typename... Args>
    requires std::constructible_from<T, Args...>
  [[maybe_unused]] T& construct(Args&&... args) noexcept(
      std::is_nothrow_constructible_v<T, Args...>);

  template <typename Func>
    requires _slot::invocable_r_exactly<Func, T>
  [[maybe_unused]] T& construct_with(Func&& func) noexcept(
      std::is_nothrow_invocable_v<Func>);

  void destruct() noexcept { value_.~T(); }

  decltype(auto) get(this auto&& self) noexcept {
    return std::forward_like<decltype(self)>(self.value_);
  }

 private:
  union {
    T value_;
  };
};

template <_slot::object T>
class slot<T, true> {
  static_assert(std::is_nothrow_destructible_v<T>);

 public:
  slot() noexcept {}
  ~slot() {}

  slot(const slot&) = delete;
  slot& operator=(const slot&) = delete;
  slot(slot&&) = delete;
  slot& operator=(slot&&) = delete;

  template <typename... Args>
    requires std::constructible_from<T, Args...>
  [[maybe_unused]] T& construct(Args&&... args) noexcept(
      std::is_nothrow_constructible_v<T, Args...>);

  template <typename Func>
    requires _slot::invocable_r_exactly<Func, T>
  [[maybe_unused]] T& construct_with(Func&& func) noexcept(
      std::is_nothrow_invocable_v<Func>);

  void destruct() noexcept { std::destroy_at(ptr()); }

  decltype(auto) get(this auto&& self) noexcept {
    return std::forward_like<decltype(self)>(*self.ptr());
  }

 private:
  T* ptr() noexcept {
    return std::launder(reinterpret_cast<T*>(storage_.data));
  }
  const T* ptr() const noexcept {
    return std::launder(reinterpret_cast<const T*>(storage_.data));
  }

  aligned_storage_for_t<T> storage_;
};

template <coro::reference R, bool aligned>
class slot<R, aligned> {
  using value_type = std::remove_reference_t<R>;

 public:
  slot() noexcept : value_(nullptr) {}
  ~slot() {}

  template <typename U>
    requires std::convertible_to<U&&, R> && std::constructible_from<R, U&&> &&
             (!coro::reference_converts_from_temporary_v<R, U&&>)
  [[maybe_unused]] R construct(U&& value CORO_LIFETIME_CAPTURE_BY(this)) noexcept(
      std::is_nothrow_constructible_v<R, U&&>);

  template <typename Func>
    requires _slot::invocable_r_exactly<Func, R>
  [[maybe_unused]] R construct_with(Func&& func) noexcept(
      std::is_nothrow_invocable_v<Func>);

  void destruct() noexcept {}

  R get() const noexcept { return static_cast<R>(*value_); }

 private:
  value_type* value_;
};

template <bool aligned>
class slot<void, aligned> {
 public:
  slot() noexcept = default;
  ~slot() = default;

  void construct() noexcept {}

  template <typename Func>
    requires _slot::invocable_r_exactly<Func, void>
  void construct_with(Func&& func) noexcept(std::is_nothrow_invocable_v<Func>);

  void destruct() noexcept {}

  void get() noexcept {}
};

template <_slot::object T>
template <typename... Args>
  requires std::constructible_from<T, Args...>
CORO_INLINE T& slot<T, false>::construct(Args&&... args) noexcept(
    std::is_nothrow_constructible_v<T, Args...>) {
  return *::new (const_cast<void*>(static_cast<const volatile void*>(
      std::addressof(value_)))) T(std::forward<Args>(args)...);
}

template <_slot::object T>
template <typename Func>
  requires _slot::invocable_r_exactly<Func, T>
CORO_INLINE T& slot<T, false>::construct_with(Func&& func) noexcept(
    std::is_nothrow_invocable_v<Func>) {
  return *::new (const_cast<void*>(static_cast<const volatile void*>(
      std::addressof(value_)))) T(std::forward<Func>(func)());
}

template <_slot::object T>
template <typename... Args>
  requires std::constructible_from<T, Args...>
CORO_INLINE T& slot<T, true>::construct(Args&&... args) noexcept(
    std::is_nothrow_constructible_v<T, Args...>) {
  return *::new (static_cast<void*>(storage_.data))
      T(std::forward<Args>(args)...);
}

template <_slot::object T>
template <typename Func>
  requires _slot::invocable_r_exactly<Func, T>
CORO_INLINE T& slot<T, true>::construct_with(Func&& func) noexcept(
    std::is_nothrow_invocable_v<Func>) {
  return *::new (static_cast<void*>(storage_.data))
      T(std::forward<Func>(func)());
}

template <coro::reference R, bool aligned>
template <typename U>
  requires std::convertible_to<U&&, R> && std::constructible_from<R, U&&> &&
           (!coro::reference_converts_from_temporary_v<R, U&&>)
CORO_INLINE R slot<R, aligned>::construct(
    U&& value CORO_LIFETIME_CAPTURE_BY(this)) noexcept(
    std::is_nothrow_constructible_v<R, U&&>) {
  R bound(std::forward<U>(value));
  value_ = std::addressof(bound);
  return get();
}

template <coro::reference R, bool aligned>
template <typename Func>
  requires _slot::invocable_r_exactly<Func, R>
CORO_INLINE R slot<R, aligned>::construct_with(Func&& func) noexcept(
    std::is_nothrow_invocable_v<Func>) {
  R value = std::forward<Func>(func)();
  value_ = std::addressof(value);
  return get();
}

template <bool aligned>
template <typename Func>
  requires _slot::invocable_r_exactly<Func, void>
CORO_INLINE void slot<void, aligned>::construct_with(Func&& func) noexcept(
    std::is_nothrow_invocable_v<Func>) {
  std::forward<Func>(func)();
}

template <bool aligned>
class slot<const void, aligned> : public slot<void, aligned> {};

template <typename T, bool aligned, typename... Args>
  requires requires(slot<T, aligned>& s, Args&&... args) {
    s.construct(std::forward<Args>(args)...);
  }
[[maybe_unused]] CORO_INLINE decltype(auto) slot_emplace(
    slot<T, aligned>& s,
    Args&&... args) noexcept(std::is_void_v<T> ||
                             std::is_nothrow_constructible_v<T, Args...>) {
  auto* p = ::new (std::addressof(s)) slot<T, aligned>{};
  scope_guard guard{[p]() noexcept { p->~slot(); }};

  p->construct(std::forward<Args>(args)...);
  guard.release();

  return p->get();
}

template <typename T, bool aligned, typename Func>
  requires requires(slot<T, aligned>& s, Func&& f) {
    s.construct_with(std::forward<Func>(f));
  }
[[maybe_unused]] CORO_INLINE decltype(auto) slot_emplace_with(
    slot<T, aligned>& s,
    Func&& func) noexcept(std::is_nothrow_invocable_v<Func>) {
  auto* p = ::new (std::addressof(s)) slot<T, aligned>{};
  scope_guard guard{[p]() noexcept { p->~slot(); }};

  p->construct_with(std::forward<Func>(func));
  guard.release();

  return p->get();
}

template <typename T, bool aligned>
CORO_FUNC void slot_destroy(slot<T, aligned>& s) noexcept {
  s.destruct();
  s.~slot();
}

}  // namespace coro::utils

#endif  // CORO_UTILS_SLOT_H
