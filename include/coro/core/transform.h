#ifndef CORO_CORE_TRANSFORM_H
#define CORO_CORE_TRANSFORM_H

#include <concepts>
#include <coroutine>
#include <type_traits>
#include <utility>

#include "coro/defs.h"
#include "coro/type_traits.h"
#include "coro/utils/get_awaiter.h"

namespace coro {

namespace _transform {

template <typename Func, typename Awaitable>
class transform_awaiter {
  using underlying_awaiter_t = awaiter_t<Awaitable>;
  using underlying_await_result_t =
      decltype(std::declval<std::add_lvalue_reference_t<underlying_awaiter_t>>()
                   .await_resume());

 public:
  transform_awaiter(Func&& func, Awaitable&& awaitable) noexcept(
      std::is_nothrow_move_constructible_v<Func> &&
      std::is_nothrow_move_constructible_v<underlying_awaiter_t> &&
      noexcept(utils::get_awaiter(std::forward<Awaitable>(awaitable))))
      : func_(std::forward<Func>(func)),
        awaiter_(utils::get_awaiter(std::forward<Awaitable>(awaitable))) {}

  decltype(auto) await_ready() noexcept(noexcept(awaiter_.await_ready()));

  template <typename Promise>
  decltype(auto) await_suspend(std::coroutine_handle<Promise> coro) noexcept(
      noexcept(awaiter_.await_suspend(coro)));

  decltype(auto) await_resume() noexcept(std::is_nothrow_invocable_v<Func> &&
                                         noexcept(awaiter_.await_resume()))
    requires std::is_void_v<underlying_await_result_t>;

  decltype(auto) await_resume() noexcept(
      std::is_nothrow_invocable_v<Func, underlying_await_result_t> &&
      noexcept(awaiter_.await_resume()))
    requires(!std::is_void_v<underlying_await_result_t>);

 private:
  Func&& func_;
  underlying_awaiter_t awaiter_;
};

template <typename Func, typename Awaitable>
class CORO_AWAIT_ELIDABLE transform_awaitable {
  static_assert(!std::is_lvalue_reference_v<Func>);
  static_assert(!std::is_lvalue_reference_v<Awaitable>);

 public:
  template <typename F, typename A>
    requires(std::constructible_from<Func, F&&> &&
             std::constructible_from<Awaitable, A&&>)
  explicit transform_awaitable(F&& f, A&& a) noexcept(
      std::is_nothrow_constructible_v<Func, F&&> &&
      std::is_nothrow_constructible_v<Awaitable, A&&>)
      : func_(std::forward<F>(f)), awaitable_(std::forward<A>(a)) {}

  transform_awaiter<const Func&, const Awaitable&> operator co_await()
      const& CORO_LIFETIMEBOUND;
  transform_awaiter<Func&, Awaitable&> operator co_await() &
      CORO_LIFETIMEBOUND;
  transform_awaiter<Func&&, Awaitable&&> operator co_await()
      && CORO_LIFETIMEBOUND;

 private:
  CORO_NO_UNIQUE_ADDRESS Func func_;
  Awaitable awaitable_;
};

template <typename Func>
struct transform_adopt {
  CORO_NO_UNIQUE_ADDRESS Func func;

  template <typename F>
  explicit transform_adopt(std::in_place_t, F&& f) noexcept(
      std::is_nothrow_constructible_v<Func, F&&>)
      : func(std::forward<F>(f)) {}
};

}  // namespace _transform

template <typename Func, awaitable Awaitable>
  requires std::constructible_from<std::decay_t<Func>, Func&&> &&
           std::constructible_from<std::remove_cvref_t<Awaitable>, Awaitable&&>
CORO_NOINLINE auto transform(Func&& func,
                            Awaitable&& awaitable CORO_AWAIT_ELIDABLE_ARG) {
  return _transform::transform_awaitable<std::decay_t<Func>,
                                         std::remove_cvref_t<Awaitable>>(
      std::forward<Func>(func), std::forward<Awaitable>(awaitable));
}

template <typename Func>
  requires std::constructible_from<std::decay_t<Func>, Func&&>
CORO_NOINLINE auto transform(Func&& func) {
  return _transform::transform_adopt<std::decay_t<Func>>{
      std::in_place, std::forward<Func>(func)};
}

template <awaitable Awaitable, typename Func>
CORO_NOINLINE decltype(auto) operator|(
    Awaitable&& awaitable CORO_AWAIT_ELIDABLE_ARG,
    _transform::transform_adopt<Func>&& adopt) {
  return transform(std::forward<Func>(adopt.func),
                   std::forward<Awaitable>(awaitable));
}

template <awaitable Awaitable, typename Func>
CORO_NOINLINE decltype(auto) operator|(
    Awaitable&& awaitable CORO_AWAIT_ELIDABLE_ARG,
    const _transform::transform_adopt<Func>& adopt) {
  return transform(adopt.func, std::forward<Awaitable>(awaitable));
}

template <awaitable Awaitable, typename Func>
CORO_NOINLINE decltype(auto) operator|(
    Awaitable&& awaitable CORO_AWAIT_ELIDABLE_ARG,
    _transform::transform_adopt<Func>& adopt) {
  return transform(adopt.func, std::forward<Awaitable>(awaitable));
}

}  // namespace coro

#include "coro/detail/core/transform.inl"

#endif  // CORO_CORE_TRANSFORM_H
