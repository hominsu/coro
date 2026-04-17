#ifndef CORO_CORE_INDESTRUCTIBLE_H
#define CORO_CORE_INDESTRUCTIBLE_H

#include <concepts>
#include <initializer_list>
#include <memory>
#include <type_traits>
#include <utility>

#include "aligned_storage.h"

namespace coro::utils {

template <typename T>
class indestructible final {
 public:
  constexpr indestructible() noexcept(
      std::is_nothrow_default_constructible_v<T>)
    requires(std::default_initializable<T>)
  {
    std::construct_at(get());
  }

  template <typename U = T>
    requires(std::constructible_from<T, U &&> &&
             !std::same_as<std::remove_cvref_t<U>, indestructible>)
  explicit(!std::convertible_to<U &&, T>) constexpr indestructible(
      U &&u) noexcept(std::is_nothrow_constructible_v<T, U &&>) {
    std::construct_at(get(), std::forward<U>(u));
  }

  template <typename... Args>
    requires std::constructible_from<T, Args &&...>
  explicit constexpr indestructible(Args &&...args) noexcept(
      std::is_nothrow_constructible_v<T, Args &&...>) {
    std::construct_at(get(), std::forward<Args>(args)...);
  }

  template <typename U, typename... Args>
    requires std::constructible_from<T, std::initializer_list<U> &, Args &&...>
  explicit constexpr indestructible(
      std::initializer_list<U> il,
      Args &&...args) noexcept(std::
                                   is_nothrow_constructible_v<
                                       T, std::initializer_list<U> &,
                                       Args &&...>) {
    std::construct_at(get(), il, std::forward<Args>(args)...);
  }

  indestructible(indestructible const &) = delete;
  indestructible &operator=(indestructible const &) = delete;

  constexpr T *get() noexcept { return reinterpret_cast<T *>(storage_.data); }
  constexpr T const *get() const noexcept {
    return reinterpret_cast<T const *>(storage_.data);
  }

  constexpr T &operator*() noexcept { return *get(); }
  constexpr T const &operator*() const noexcept { return *get(); }

  constexpr T *operator->() noexcept { return get(); }
  constexpr T const *operator->() const noexcept { return get(); }

 private:
  aligned_storage_for_t<T> storage_;
};

}  // namespace coro::utils

#endif  // CORO_CORE_INDESTRUCTIBLE_H
