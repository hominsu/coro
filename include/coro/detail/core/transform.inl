#ifndef CORO_CORE_TRANSFORM_INL
#define CORO_CORE_TRANSFORM_INL

#include <coroutine>
#include <functional>
#include <utility>

#include "coro/defs.h"

namespace coro::_transform {

template <typename Func, typename Awaitable>
CORO_INLINE decltype(auto)
transform_awaiter<Func, Awaitable>::await_ready() noexcept(
    noexcept(awaiter_.await_ready())) {
  return awaiter_.await_ready();
}

template <typename Func, typename Awaitable>
template <typename Promise>
CORO_INLINE decltype(auto) transform_awaiter<Func, Awaitable>::await_suspend(
    std::coroutine_handle<Promise>
        coro) noexcept(noexcept(awaiter_.await_suspend(coro))) {
  return awaiter_.await_suspend(coro);
}

template <typename Func, typename Awaitable>
CORO_INLINE decltype(auto)
transform_awaiter<Func, Awaitable>::await_resume() noexcept(
    std::is_nothrow_invocable_v<Func> && noexcept(awaiter_.await_resume()))
  requires std::is_void_v<underlying_await_result_t>
{
  awaiter_.await_resume();
  return std::invoke(std::forward<Func>(func_));
}

template <typename Func, typename Awaitable>
CORO_INLINE decltype(auto)
transform_awaiter<Func, Awaitable>::await_resume() noexcept(
    std::is_nothrow_invocable_v<Func, underlying_await_result_t> &&
    noexcept(awaiter_.await_resume()))
  requires(!std::is_void_v<underlying_await_result_t>)
{
  return std::invoke(std::forward<Func>(func_), awaiter_.await_resume());
}

template <typename Func, typename Awaitable>
CORO_INLINE transform_awaiter<const Func&, const Awaitable&>
transform_awaitable<Func, Awaitable>::operator co_await() const&
    CORO_LIFETIMEBOUND {
  return {func_, awaitable_};
}

template <typename Func, typename Awaitable>
CORO_INLINE transform_awaiter<Func&, Awaitable&>
transform_awaitable<Func, Awaitable>::operator co_await() &
    CORO_LIFETIMEBOUND {
  return {func_, awaitable_};
}

template <typename Func, typename Awaitable>
CORO_INLINE transform_awaiter<Func&&, Awaitable&&>
transform_awaitable<Func, Awaitable>::operator co_await() &&
    CORO_LIFETIMEBOUND {
  return {std::move(func_), std::move(awaitable_)};
}

}  // namespace coro::_transform

#endif  // CORO_CORE_TRANSFORM_INL
