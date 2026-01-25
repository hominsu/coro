#ifndef CORO_DETAIL_CORE_BOX_INL
#define CORO_DETAIL_CORE_BOX_INL

#include <memory>
#include <type_traits>

#include "coro/defs.h"

namespace coro {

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

}  // namespace coro

#endif  // CORO_DETAIL_CORE_BOX_INL