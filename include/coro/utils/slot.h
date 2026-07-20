#ifndef CORO_UTILS_SLOT_H
#define CORO_UTILS_SLOT_H

#include <memory>
#include <new>
#include <type_traits>
#include <utility>

#include "aligned_storage.h"
#include "coro/defs.h"
#include "scoped_guard.h"

namespace coro::utils {

template <typename T, bool aligned = false>
class slot;

template <typename T>
  requires(!std::is_void_v<T> && !std::is_reference_v<T>)
class slot<T, false> {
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
  requires(!std::is_void_v<T> && !std::is_reference_v<T>)
class slot<T, true> {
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

  void destruct() noexcept { std::destroy_at(ptr()); }

  T& get() & noexcept { return *ptr(); }
  T&& get() && noexcept { return static_cast<T&&>(*ptr()); }
  const T& get() const& noexcept { return *ptr(); }
  const T&& get() const&& noexcept { return static_cast<const T&&>(*ptr()); }

 private:
  T* ptr() noexcept {
    return std::launder(reinterpret_cast<T*>(storage_.data));
  }
  const T* ptr() const noexcept {
    return std::launder(reinterpret_cast<const T*>(storage_.data));
  }

  aligned_storage_for_t<T> storage_;
};

template <typename T, bool aligned>
class slot<T&, aligned> {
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

template <typename T, bool aligned>
class slot<T&&, aligned> {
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

template <bool aligned>
class slot<void, aligned> {
 public:
  slot() noexcept = default;
  ~slot() = default;

  void construct() noexcept {}

  template <typename Func>
  void construct_with(Func&& func) noexcept(std::is_nothrow_invocable_v<Func>);

  void destruct() noexcept {}

  void get() noexcept {}
};

template <typename T>
  requires(!std::is_void_v<T> && !std::is_reference_v<T>)
template <typename... Args>
CORO_INLINE T& slot<T, false>::construct(Args&&... args) noexcept(
    std::is_nothrow_constructible_v<T, Args...>) {
  return *::new (static_cast<void*>(std::addressof(value_)))
      T(std::forward<Args>(args)...);
}

template <typename T>
  requires(!std::is_void_v<T> && !std::is_reference_v<T>)
template <typename Func>
CORO_INLINE T& slot<T, false>::construct_with(Func&& func) noexcept(
    std::is_nothrow_invocable_v<Func>) {
  static_assert(
      std::is_same_v<std::invoke_result_t<Func>, T>,
      "Return type of func() must be exactly T to permit copy-elision.");
  return *::new (static_cast<void*>(std::addressof(value_)))
      T(std::forward<Func>(func)());
}

template <typename T>
  requires(!std::is_void_v<T> && !std::is_reference_v<T>)
template <typename... Args>
CORO_INLINE T& slot<T, true>::construct(Args&&... args) noexcept(
    std::is_nothrow_constructible_v<T, Args...>) {
  return *::new (static_cast<void*>(storage_.data))
      T(std::forward<Args>(args)...);
}

template <typename T>
  requires(!std::is_void_v<T> && !std::is_reference_v<T>)
template <typename Func>
CORO_INLINE T& slot<T, true>::construct_with(Func&& func) noexcept(
    std::is_nothrow_invocable_v<Func>) {
  static_assert(
      std::is_same_v<std::invoke_result_t<Func>, T>,
      "Return type of func() must be exactly T to permit copy-elision.");
  return *::new (static_cast<void*>(storage_.data))
      T(std::forward<Func>(func)());
}

template <typename T, bool aligned>
CORO_FUNC T& slot<T&, aligned>::construct(T& value) noexcept {
  value_ = std::addressof(value);
  return value;
}

template <typename T, bool aligned>
template <typename Func>
CORO_INLINE T& slot<T&, aligned>::construct_with(Func&& func) noexcept(
    std::is_nothrow_invocable_v<Func>) {
  static_assert(std::is_same_v<std::invoke_result_t<Func>, T&>);
  value_ = std::addressof(std::forward<Func>(func)());
  return get();
}

template <typename T, bool aligned>
CORO_FUNC T&& slot<T&&, aligned>::construct(T&& value) noexcept {
  value_ = std::addressof(value);
  return static_cast<T&&>(value);
}

template <typename T, bool aligned>
template <typename Func>
CORO_INLINE T&& slot<T&&, aligned>::construct_with(Func&& func) noexcept(
    std::is_nothrow_invocable_v<Func>) {
  static_assert(std::is_same_v<std::invoke_result_t<Func>, T&&>);
  T&& value = std::forward<Func>(func)();
  value_ = std::addressof(value);
  return get();
}

template <bool aligned>
template <typename Func>
CORO_INLINE void slot<void, aligned>::construct_with(Func&& func) noexcept(
    std::is_nothrow_invocable_v<Func>) {
  static_assert(std::is_void_v<std::invoke_result_t<Func>>);
  std::forward<Func>(func)();
}

template <bool aligned>
class slot<const void, aligned> : public slot<void, aligned> {};

template <typename T, bool aligned, typename... Args>
[[maybe_unused]] CORO_INLINE decltype(auto) slot_emplace(
    slot<T, aligned>& s,
    Args&&... args) noexcept(std::is_nothrow_constructible_v<T, Args...>) {
  auto* p = ::new (std::addressof(s)) slot<T, aligned>{};
  scope_guard guard{[p]() noexcept { p->~slot(); }};
  
  decltype(auto) t = p->construct(std::forward<Args>(args)...);
  guard.release();
  
  return std::forward<decltype(t)>(t);
}

template <typename T, bool aligned, typename Func>
[[maybe_unused]] CORO_INLINE decltype(auto) slot_emplace_with(
    slot<T, aligned>& s,
    Func func) noexcept(std::is_nothrow_invocable_v<Func>) {
  auto* p = ::new (std::addressof(s)) slot<T, aligned>{};
  scope_guard guard{[p]() noexcept { p->~slot(); }};

  decltype(auto) t = p->construct_with(std::forward<Func>(func));
  guard.release();
  
  return std::forward<decltype(t)>(t);
}

template <bool aligned>
CORO_FUNC void slot_emplace(slot<void, aligned>& s) noexcept {
  (::new (std::addressof(s)) slot<void, aligned>{})->construct();
}

template <typename T, bool aligned>
CORO_FUNC void slot_destroy(slot<T, aligned>& s) noexcept {
  s.destruct();
  s.~slot();
}

}  // namespace coro::utils

#endif  // CORO_UTILS_SLOT_H
