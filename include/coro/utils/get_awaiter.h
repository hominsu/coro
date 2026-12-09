#ifndef CORO_UTILS_GET_AWAITER_H
#define CORO_UTILS_GET_AWAITER_H

#include <concepts>
#include <coroutine>
#include <type_traits>
#include <utility>

#include "coro/defs.h"

namespace coro::utils {

namespace detail {

template <typename T>
using member_co_await_result_t =
    decltype(std::declval<T>().operator co_await());

template <typename T>
using free_co_await_result_t =
    decltype(operator co_await(std::declval<T>()));

template <typename T>
concept has_member_co_awaiter = requires {
  typename member_co_await_result_t<T>;
};

template <typename T>
concept has_free_co_awaiter = requires {
  typename free_co_await_result_t<T>;
};

template <typename T>
inline constexpr bool is_coroutine_handle_v = false;

template <typename Promise>
inline constexpr bool
    is_coroutine_handle_v<std::coroutine_handle<Promise>> = true;

template <typename T>
concept await_suspend_result =
    std::same_as<T, void> || std::same_as<T, bool> ||
    is_coroutine_handle_v<std::remove_cv_t<T>>;

template <typename T>
concept is_awaiter = requires(T&& t, std::coroutine_handle<> h) {
  (t.await_ready() ? 0 : 1);
  { t.await_suspend(h) } -> await_suspend_result;
  t.await_resume();
};

// A by-value result is materialized by co_await, even though decltype
// above can name the type without checking its destructor.
template <typename T>
concept valid_co_await_result =
    is_awaiter<T> && (std::is_reference_v<T> || std::is_destructible_v<T>);

template <typename T>
concept valid_member_co_awaiter =
    has_member_co_awaiter<T> &&
    valid_co_await_result<member_co_await_result_t<T>>;

template <typename T>
concept valid_free_co_awaiter =
    has_free_co_awaiter<T> && valid_co_await_result<free_co_await_result_t<T>>;

}  // namespace detail

template <typename T>
  requires detail::valid_member_co_awaiter<T>
decltype(auto) get_awaiter(T&& value) noexcept(
    noexcept(std::forward<T>(value).operator co_await())) {
  return std::forward<T>(value).operator co_await();
}

template <typename T>
  requires(!detail::has_member_co_awaiter<T> &&
           detail::valid_free_co_awaiter<T>)
decltype(auto) get_awaiter(T&& value) noexcept(
    noexcept(operator co_await(std::forward<T>(value)))) {
  return operator co_await(std::forward<T>(value));
}

template <typename T>
  requires(!detail::has_member_co_awaiter<T> &&
           !detail::has_free_co_awaiter<T> && detail::is_awaiter<T>)
T&& get_awaiter(T&& value CORO_LIFETIMEBOUND) noexcept {
  return std::forward<T>(value);
}

template <typename T>
  requires(!detail::has_member_co_awaiter<T> &&
           !detail::has_free_co_awaiter<T> && !detail::is_awaiter<T>)
void get_awaiter(T&&) = delete;

}  // namespace coro::utils

#endif  // CORO_UTILS_GET_AWAITER_H
