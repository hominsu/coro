#ifndef CORO_UTILS_GET_AWAITER_H
#define CORO_UTILS_GET_AWAITER_H

#include <concepts>
#include <coroutine>
#include <utility>

#include "coro/defs.h"

namespace coro::utils {

namespace detail {

template <typename T>
concept has_member_co_awaiter = requires(T&& t) {
  { std::forward<T>(t).operator co_await() };
};

template <typename T>
concept has_free_co_awaiter = requires(T&& t) {
  { operator co_await(std::forward<T>(t)) };
};

template <typename T>
concept is_awaiter = requires(T&& t, std::coroutine_handle<> h) {
  { t.await_ready() } -> std::convertible_to<bool>;
  { t.await_suspend(h) };
  { t.await_resume() };
};

}  // namespace detail

template <typename T>
  requires detail::has_member_co_awaiter<T>
decltype(auto) get_awaiter(T&& value) noexcept(
    noexcept(std::forward<T>(value).operator co_await())) {
  return std::forward<T>(value).operator co_await();
}

template <typename T>
  requires(!detail::has_member_co_awaiter<T> && detail::has_free_co_awaiter<T>)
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
