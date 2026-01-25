#ifndef CORO_CORE_BOX_H
#define CORO_CORE_BOX_H

#include <type_traits>

#include "coro/utils/scoped_guard.h"

namespace coro {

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

}  // namespace coro

#include "coro/detail/core/box.inl"

#endif  // CORO_CORE_BOX_H
