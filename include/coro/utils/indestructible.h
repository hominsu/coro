#ifndef CORO_CORE_INDESTRUCTIBLE_H
#define CORO_CORE_INDESTRUCTIBLE_H

#include <concepts>
#include <initializer_list>
#include <memory>
#include <type_traits>
#include <utility>

namespace coro::utils {

template <typename T>
class indestructible final {
 public:
  constexpr indestructible() noexcept(
      std::is_nothrow_default_constructible_v<T>)
    requires(std::default_initializable<T>)
      : value_() {}

  template <typename U = T>
    requires(std::constructible_from<T, U&&> &&
             !std::same_as<std::remove_cvref_t<U>, indestructible>)
  explicit(!std::convertible_to<U&&, T>) constexpr indestructible(
      U&& u) noexcept(std::is_nothrow_constructible_v<T, U&&>)
      : value_(std::forward<U>(u)) {}

  template <typename... Args>
    requires std::constructible_from<T, Args&&...>
  explicit constexpr indestructible(Args&&... args) noexcept(
      std::is_nothrow_constructible_v<T, Args&&...>)
      : value_(std::forward<Args>(args)...) {}

  template <typename U, typename... Args>
    requires std::constructible_from<T, std::initializer_list<U>&, Args&&...>
  explicit constexpr indestructible(
      std::initializer_list<U> il,
      Args&&... args) noexcept(std::
                                   is_nothrow_constructible_v<
                                       T, std::initializer_list<U>&,
                                       Args&&...>)
      : value_(il, std::forward<Args>(args)...) {}

  indestructible(indestructible const&) = delete;
  indestructible& operator=(indestructible const&) = delete;

  constexpr ~indestructible() {}
  constexpr ~indestructible()
      requires std::is_trivially_destructible_v<T> = default;

  constexpr T* get() noexcept { return std::addressof(value_); }
  constexpr T const* get() const noexcept { return std::addressof(value_); }

  constexpr T& operator*() noexcept { return *get(); }
  constexpr T const& operator*() const noexcept { return *get(); }

  constexpr T* operator->() noexcept { return get(); }
  constexpr T const* operator->() const noexcept { return get(); }

 private:
  union {
    T value_;
  };
};

}  // namespace coro::utils

#endif  // CORO_CORE_INDESTRUCTIBLE_H
