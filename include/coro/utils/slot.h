#ifndef CORO_UTILS_SLOT_H
#define CORO_UTILS_SLOT_H

#include <memory>
#include <type_traits>
#include <utility>

#include "coro/defs.h"
#include "scoped_guard.h"

namespace coro::utils {

template <typename T>
class slot {
  static_assert(std::is_nothrow_destructible_v<T>);

 public:
  slot() noexcept {}
  ~slot() {}

  template <typename... Args>
  [[maybe_unused]] T& construct(Args&&... args) noexcept(
      std::is_nothrow_constructible_v<T, Args...>);

  template <typename Func>
  [[maybe_unused]] T& construct_with(Func&& func) noexcept(
      std::is_nothrow_invocable_v<Func>);

  void destruct() noexcept { value_.~T(); }

  T& get() & noexcept { return value_; }
  T&& get() && noexcept { return static_cast<T&&>(value_); }
  const T& get() const& noexcept { return value_; }
  const T&& get() const&& noexcept { return static_cast<const T&&>(value_); }

 private:
  union {
    T value_;
  };
};

template <typename T>
class slot<T&> {
 public:
  slot() noexcept : value_(nullptr) {}
  ~slot() {}

  [[maybe_unused]] T& construct(T& value) noexcept;

  template <typename Func>
  [[maybe_unused]] T& construct_with(Func&& func) noexcept(
      std::is_nothrow_invocable_v<Func>);

  void destruct() noexcept {}

  T& get() const noexcept { return *value_; }

 private:
  T* value_;
};

template <typename T>
class slot<T&&> {
 public:
  slot() noexcept : value_(nullptr) {}
  ~slot() {}

  [[maybe_unused]] T&& construct(T&& value) noexcept;

  template <typename Func>
  [[maybe_unused]] T&& construct_with(Func&& func) noexcept(
      std::is_nothrow_invocable_v<Func>);

  void destruct() noexcept {}

  T&& get() const noexcept { return static_cast<T&&>(*value_); }

 private:
  T* value_;
};

template <>
class slot<void> {
 public:
  slot() noexcept = default;
  ~slot() = default;

  void construct() noexcept {}

  template <typename Func>
  void construct_with(Func&& func) noexcept(std::is_nothrow_invocable_v<Func>);

  void destruct() noexcept {}

  void get() noexcept {}
};

template <>
class slot<const void> : public slot<void> {};

template <typename T>
template <typename... Args>
CORO_INLINE T& slot<T>::construct(Args&&... args) noexcept(
    std::is_nothrow_constructible_v<T, Args...>) {
  return *::new (static_cast<void*>(std::addressof(value_)))
      T(std::forward<Args>(args)...);
}

template <typename T>
template <typename Func>
CORO_INLINE T& slot<T>::construct_with(Func&& func) noexcept(
    std::is_nothrow_invocable_v<Func>) {
  static_assert(
      std::is_same_v<std::invoke_result_t<Func>, T>,
      "Return type of func() must be exactly T to permit copy-elision.");
  return *::new (static_cast<void*>(std::addressof(value_)))
      T(std::forward<Func>(func)());
}

template <typename T>
CORO_INLINE T& slot<T&>::construct(T& value) noexcept {
  value_ = std::addressof(value);
  return value;
}

template <typename T>
template <typename Func>
CORO_INLINE T& slot<T&>::construct_with(Func&& func) noexcept(
    std::is_nothrow_invocable_v<Func>) {
  static_assert(std::is_same_v<std::invoke_result_t<Func>, T&>);
  value_ = std::addressof(std::forward<Func>(func)());
  return get();
}

template <typename T>
CORO_INLINE T&& slot<T&&>::construct(T&& value) noexcept {
  value_ = std::addressof(value);
  return static_cast<T&&>(value);
}

template <typename T>
template <typename Func>
CORO_INLINE T&& slot<T&&>::construct_with(Func&& func) noexcept(
    std::is_nothrow_invocable_v<Func>) {
  static_assert(std::is_same_v<std::invoke_result_t<Func>, T&&>);
  T&& value = std::forward<Func>(func)();
  value_ = std::addressof(value);
  return get();
}

template <typename Func>
CORO_INLINE void slot<void>::construct_with(Func&& func) noexcept(
    std::is_nothrow_invocable_v<Func>) {
  static_assert(std::is_void_v<std::invoke_result_t<Func>>);
  std::forward<Func>(func)();
}

template <typename T, typename... Args>
[[maybe_unused]] CORO_INLINE T& slot_emplace(slot<T>& s, Args&&... args) noexcept(
    std::is_nothrow_constructible_v<T, Args...>) {
  auto* p = ::new (std::addressof(s)) slot<T>{};
  scope_guard guard{[p]() noexcept { p->~slot(); }};
  decltype(auto) t = p->construct(std::forward<Args>(args)...);
  guard.release();
  return t;
}

template <typename T, typename Func>
[[maybe_unused]] CORO_INLINE T& slot_emplace_with(slot<T>& s, Func func) noexcept(
    std::is_nothrow_invocable_v<Func>) {
  auto* p = ::new (std::addressof(s)) slot<T>{};
  scope_guard guard{[p]() noexcept { p->~slot(); }};
  decltype(auto) t = p->construct_with(std::forward<Func>(func));
  guard.release();
  return t;
}

CORO_FUNC void slot_emplace(slot<void>& s) noexcept {
  (::new (std::addressof(s)) slot<void>{})->construct();
}

template <typename T>
CORO_FUNC void slot_destroy(slot<T>& s) noexcept {
  s.destruct();
  s.~slot();
}

}  // namespace coro::utils

#endif  // CORO_UTILS_SLOT_H
