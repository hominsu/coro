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
  using result_type = value_type::result_type;

 public:
  template <typename Awaitable>
    requires std::constructible_from<T, Awaitable&&>
  explicit awaitable_holder(Awaitable&& awaitable) noexcept(
      std::is_nothrow_constructible_v<T, Awaitable&&>) {
    emplace(std::forward<Awaitable>(awaitable));
  }

  awaitable_holder(const awaitable_holder&) = delete;
  awaitable_holder& operator=(const awaitable_holder&) = delete;

  awaitable_holder(awaitable_holder&& rhs) noexcept(
      std::is_nothrow_constructible_v<
          T, decltype(std::declval<awaitable_holder&&>().get())>)
    requires std::constructible_from<
        T, decltype(std::declval<awaitable_holder&&>().get())>;

  awaitable_holder& operator=(awaitable_holder&& rhs) noexcept(
      std::is_nothrow_constructible_v<
          T, decltype(std::declval<awaitable_holder&&>().get())>)
    requires std::constructible_from<
        T, decltype(std::declval<awaitable_holder&&>().get())>;

  decltype(auto) get() & noexcept;
  decltype(auto) get() const& noexcept;
  decltype(auto) get() && noexcept;
  decltype(auto) get() const&& noexcept;

 private:
  template <typename Awaitable>
    requires std::constructible_from<T, Awaitable&&>
  void emplace(Awaitable&& awaitable) noexcept(
      std::is_nothrow_constructible_v<T, Awaitable&&>);

 protected:
  value_type value_;
};

template <typename T>
CORO_INLINE
awaitable_holder<T>::awaitable_holder(awaitable_holder&& rhs) noexcept(
    std::is_nothrow_constructible_v<
        T, decltype(std::declval<awaitable_holder&&>().get())>)
  requires std::constructible_from<
      T, decltype(std::declval<awaitable_holder&&>().get())>
{
  if (rhs.value_.type == result_type::value) {
    emplace(std::move(rhs).get());
    rhs.value_.reset();
  }
}

template <typename T>
CORO_INLINE awaitable_holder<T>&
awaitable_holder<T>::operator=(awaitable_holder&& rhs) noexcept(
    std::is_nothrow_constructible_v<
        T, decltype(std::declval<awaitable_holder&&>().get())>)
  requires std::constructible_from<
      T, decltype(std::declval<awaitable_holder&&>().get())>
{
  if (this != std::addressof(rhs)) {
    if (rhs.value_.type == result_type::value) {
      emplace(std::move(rhs).get());
      rhs.value_.reset();
    } else {
      value_.reset();
    }
  }
  return *this;
}

template <typename T>
CORO_FUNC decltype(auto) awaitable_holder<T>::get() & noexcept {
  return value_.value.get();
}

template <typename T>
CORO_FUNC decltype(auto) awaitable_holder<T>::get() const& noexcept {
  return value_.value.get();
}

template <typename T>
CORO_FUNC decltype(auto) awaitable_holder<T>::get() && noexcept {
  return std::move(value_.value).get();
}

template <typename T>
CORO_FUNC decltype(auto) awaitable_holder<T>::get() const&& noexcept {
  return std::move(value_.value).get();
}

template <typename T>
template <typename Awaitable>
  requires std::constructible_from<T, Awaitable&&>
CORO_INLINE void awaitable_holder<T>::emplace(Awaitable&& awaitable) noexcept(
    std::is_nothrow_constructible_v<T, Awaitable&&>) {
  value_.reset();
  slot_emplace(value_.value, std::forward<Awaitable>(awaitable));
  value_.type = result_type::value;
}

}  // namespace coro::utils

#endif  // CORO_UTILS_AWAITABLE_HOLDER_H
