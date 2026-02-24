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
    noexcept(static_cast<underlying_awaiter_t&&>(awaiter_).await_ready())) {
  return static_cast<underlying_awaiter_t&&>(awaiter_).await_ready();
}

template <typename Func, typename Awaitable>
template <typename Promise>
CORO_INLINE decltype(auto) transform_awaiter<Func, Awaitable>::await_suspend(
    std::coroutine_handle<Promise>
        coro) noexcept(noexcept(static_cast<underlying_awaiter_t&&>(awaiter_)
                                    .await_suspend(std::move(coro)))) {
  return static_cast<underlying_awaiter_t&&>(awaiter_).await_suspend(
      std::move(coro));
}

template <typename Func, typename Awaitable>
CORO_INLINE decltype(auto)
transform_awaiter<Func, Awaitable>::await_resume() noexcept(
    std::is_nothrow_invocable_v<Func> &&
    noexcept(std::forward<underlying_awaiter_t>(awaiter_).await_resume()))
  requires std::is_void_v<underlying_await_result_t>
{
  std::forward<underlying_awaiter_t>(awaiter_).await_resume();
  return std::invoke(std::forward<Func>(func_));
}

template <typename Func, typename Awaitable>
CORO_INLINE decltype(auto)
transform_awaiter<Func, Awaitable>::await_resume() noexcept(
    std::is_nothrow_invocable_v<Func, underlying_await_result_t> &&
    noexcept(std::forward<underlying_awaiter_t>(awaiter_).await_resume()))
  requires(!std::is_void_v<underlying_await_result_t>)
{
  return std::invoke(
      std::forward<Func>(func_),
      std::forward<underlying_awaiter_t>(awaiter_).await_resume());
}

template <typename Func, typename Awaitable>
CORO_INLINE auto transform_awaitable<Func, Awaitable>::operator co_await()
    const& {
  return transform_awaiter<const Func&, const Awaitable&>(func_, awaitable_);
}

template <typename Func, typename Awaitable>
CORO_INLINE auto transform_awaitable<Func, Awaitable>::operator co_await() & {
  return transform_awaiter<Func&, Awaitable&>(func_, awaitable_);
}

template <typename Func, typename Awaitable>
CORO_INLINE auto transform_awaitable<Func, Awaitable>::operator co_await() && {
  return transform_awaiter<Func&&, Awaitable&&>(std::move(func_),
                                                std::move(awaitable_));
}

}  // namespace coro::_transform

#endif  // CORO_CORE_TRANSFORM_INL
