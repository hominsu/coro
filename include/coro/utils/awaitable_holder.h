#ifndef CORO_UTILS_AWAITABLE_HOLDER_H
#define CORO_UTILS_AWAITABLE_HOLDER_H

#include <concepts>
#include <type_traits>
#include <utility>

#include "coro/defs.h"
#include "payload.h"

namespace coro::utils {

template <typename T>
class awaitable_holder {
  using value_type = payload<T>;
  using move_result_type = decltype(std::declval<value_type&&>().get());

 public:
  template <typename Awaitable>
    requires std::constructible_from<T, Awaitable&&>
  explicit awaitable_holder(Awaitable&& awaitable) noexcept(
      std::is_nothrow_constructible_v<T, Awaitable&&>) {
    value_.emplace(std::forward<Awaitable>(awaitable));
  }

  awaitable_holder(const awaitable_holder&) = delete;
  awaitable_holder& operator=(const awaitable_holder&) = delete;

  awaitable_holder(awaitable_holder&& rhs) noexcept(
      std::is_nothrow_constructible_v<T, move_result_type>)
    requires std::constructible_from<T, move_result_type>;

  awaitable_holder& operator=(awaitable_holder&& rhs) noexcept(
      std::is_nothrow_constructible_v<T, move_result_type>)
    requires std::constructible_from<T, move_result_type>;

  decltype(auto) get() & noexcept;
  decltype(auto) get() const& noexcept;
  decltype(auto) get() && noexcept;
  decltype(auto) get() const&& noexcept;

 protected:
  value_type value_;
};

template <typename T>
CORO_INLINE
awaitable_holder<T>::awaitable_holder(awaitable_holder&& rhs) noexcept(
    std::is_nothrow_constructible_v<T, move_result_type>)
  requires std::constructible_from<T, move_result_type>
{
  if (rhs.value_.has_value()) {
    value_.emplace(std::move(rhs).get());
    rhs.value_.reset();
  }
}

template <typename T>
CORO_INLINE awaitable_holder<T>&
awaitable_holder<T>::operator=(awaitable_holder&& rhs) noexcept(
    std::is_nothrow_constructible_v<T, move_result_type>)
  requires std::constructible_from<T, move_result_type>
{
  if (this != std::addressof(rhs)) {
    if (rhs.value_.has_value()) {
      value_.emplace(std::move(rhs).get());
      rhs.value_.reset();
    } else {
      value_.reset();
    }
  }
  return *this;
}

template <typename T>
CORO_FUNC decltype(auto) awaitable_holder<T>::get() & noexcept {
  return value_.get();
}

template <typename T>
CORO_FUNC decltype(auto) awaitable_holder<T>::get() const& noexcept {
  return value_.get();
}

template <typename T>
CORO_FUNC decltype(auto) awaitable_holder<T>::get() && noexcept {
  return std::move(value_).get();
}

template <typename T>
CORO_FUNC decltype(auto) awaitable_holder<T>::get() const&& noexcept {
  return std::move(value_).get();
}

}  // namespace coro::utils

#endif  // CORO_UTILS_AWAITABLE_HOLDER_H
