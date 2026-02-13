#ifndef CORO_UTILS_BOX_H
#define CORO_UTILS_BOX_H

#include <memory>
#include <type_traits>

#include "coro/defs.h"
#include "coro/utils/scoped_guard.h"

namespace coro::utils {

template <typename T>
class box {
  static_assert(std::is_nothrow_destructible_v<T>);

 public:
  box() noexcept {}
  ~box() {}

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
class box<T&> {
 public:
  box() noexcept : value_(nullptr) {}
  ~box() {}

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
class box<T&&> {
 public:
  box() noexcept : value_(nullptr) {}
  ~box() {}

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
class box<void> {
 public:
  box() noexcept = default;
  ~box() = default;

  void construct() noexcept {}

  template <typename Func>
  void construct_with(Func&& func) noexcept(std::is_nothrow_invocable_v<Func>);

  void destruct() noexcept {}

  void get() noexcept {}
};

template <>
class box<const void> : public box<void> {};

template <typename T>
template <typename... Args>
CORO_INLINE T& box<T>::construct(Args&&... args) noexcept(
    std::is_nothrow_constructible_v<T, Args...>) {
  return *::new (static_cast<void*>(std::addressof(value_)))
      T(std::forward<Args>(args)...);
}

template <typename T>
template <typename Func>
CORO_INLINE T& box<T>::construct_with(Func&& func) noexcept(
    std::is_nothrow_invocable_v<Func>) {
  static_assert(
      std::is_same_v<std::invoke_result_t<Func>, T>,
      "Return type of func() must be exactly T to permit copy-elision.");
  return *::new (static_cast<void*>(std::addressof(value_)))
      T(std::forward<Func>(func)());
}

template <typename T>
CORO_INLINE T& box<T&>::construct(T& value) noexcept {
  value_ = std::addressof(value);
  return value;
}

template <typename T>
template <typename Func>
CORO_INLINE T& box<T&>::construct_with(Func&& func) noexcept(
    std::is_nothrow_invocable_v<Func>) {
  static_assert(std::is_same_v<std::invoke_result_t<Func>, T&>);
  value_ = std::addressof(std::forward<Func>(func)());
  return get();
}

template <typename T>
CORO_INLINE T&& box<T&&>::construct(T&& value) noexcept {
  value_ = std::addressof(value);
  return static_cast<T&&>(value);
}

template <typename T>
template <typename Func>
CORO_INLINE T&& box<T&&>::construct_with(Func&& func) noexcept(
    std::is_nothrow_invocable_v<Func>) {
  static_assert(std::is_same_v<std::invoke_result_t<Func>, T&&>);
  value_ = std::addressof(std::forward<Func>(func)());
  return get();
}

template <typename Func>
CORO_INLINE void box<void>::construct_with(Func&& func) noexcept(
    std::is_nothrow_invocable_v<Func>) {
  static_assert(std::is_void_v<std::invoke_result_t<Func>>);
  std::forward<Func>(func)();
}

template <typename T, typename... Args>
[[maybe_unused]] CORO_FUNC T& box_emplace(box<T>& b, Args&&... args) noexcept(
    std::is_nothrow_constructible_v<T, Args...>) {
  auto* p = ::new (std::addressof(b)) box<T>{};
  scope_guard guard{[p]() noexcept { p->~box(); }};
  decltype(auto) t = b.construct(std::forward<Args>(args)...);
  guard.release();
  return t;
}

template <typename T, typename Func>
[[maybe_unused]] CORO_FUNC T& box_emplace_with(box<T>& b, Func func) noexcept(
    std::is_nothrow_invocable_v<Func>) {
  auto* p = ::new (std::addressof(b)) box<T>{};
  scope_guard guard{[p]() noexcept { p->~box(); }};
  decltype(auto) t = b.construct_with(std::forward<Func>(func));
  guard.release();
  return t;
}

CORO_FUNC void box_emplace(box<void>& b) noexcept {
  (::new (std::addressof(b)) box<void>{})->construct();
}

template <typename T>
CORO_FUNC void box_destroy(box<T>& b) noexcept {
  b.destruct();
  b.~box();
}

}  // namespace coro::utils

#endif  // CORO_UTILS_BOX_H
