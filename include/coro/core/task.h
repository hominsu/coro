#ifndef CORO_CORE_TASK_H
#define CORO_CORE_TASK_H

#include <concepts>
#include <coroutine>
#include <type_traits>
#include <utility>

#include "coro/type_traits.h"
#include "coro/utils/coro_holder.h"
#include "coro/utils/return_value_or_void.h"

namespace coro {

namespace _task {

template <typename T>
class promise_base;

template <typename T>
struct final_awaiter {
  constexpr bool await_ready() const noexcept { return false; }
  constexpr void await_resume() const noexcept {}

  template <typename Promise>
    requires std::derived_from<Promise, promise_base<T>>
  std::coroutine_handle<> await_suspend(
      std::coroutine_handle<Promise> coro) const noexcept;
};

template <typename T>
class promise_base {
  friend struct final_awaiter<T>;

 public:
  promise_base() noexcept = default;

  promise_base(const promise_base&) = delete;
  promise_base(promise_base&&) = delete;
  promise_base& operator=(const promise_base&) = delete;
  promise_base& operator=(promise_base&&) = delete;

  constexpr std::suspend_always initial_suspend() const noexcept { return {}; }
  constexpr final_awaiter<T> final_suspend() const noexcept { return {}; }

  void set_continuation(std::coroutine_handle<> continuation) noexcept;

 private:
  std::coroutine_handle<> continuation_{};
};

template <typename T, bool nothrow>
struct task final {
  static_assert(!std::is_rvalue_reference_v<T>,
                "task<T&&> is not supported; use task<T> instead");

  class [[nodiscard]] type;
};

template <typename T, bool nothrow>
struct promise final : promise_base<T>,
                       utils::return_value_or_void<T, nothrow> {
  using task = task<T, nothrow>::type;

  task get_return_object() noexcept;
};

template <typename T, bool nothrow>
class CORO_AWAIT_ELIDABLE task<T, nothrow>::type final
    : public utils::coro_holder<promise<T, nothrow>> {
  template <bool rvalue>
  class awaiter;

 public:
  using promise_type = promise<T, nothrow>;
  using value_type = T;

  type() noexcept = default;
  explicit type(std::coroutine_handle<promise_type> h) noexcept
      : utils::coro_holder<promise_type>(h) {}

  [[nodiscard]] bool is_ready() const noexcept;

  template <typename Self>
    requires(!std::is_volatile_v<std::remove_reference_t<Self>>)
  auto operator co_await(this Self&& self CORO_LIFETIMEBOUND) {
    constexpr bool rvalue = !std::is_lvalue_reference_v<Self>;
    return awaiter<rvalue>{self.coro_};
  }

  std::coroutine_handle<promise_type> get_handle() noexcept
      CORO_LIFETIMEBOUND;
};

}  // namespace _task

template <typename T = void>
using task = _task::task<T, false>::type;

template <typename T = void>
using nothrow_task = _task::task<T, true>::type;

template <awaitable Awaitable,
          typename T = remove_rvalue_reference_t<awaiter_result_t<Awaitable>>>
task<T> make_task(Awaitable awaitable CORO_AWAIT_ELIDABLE_ARG) {
  co_return co_await std::move(awaitable);
}

template <awaitable Awaitable,
          typename T = remove_rvalue_reference_t<awaiter_result_t<Awaitable>>>
nothrow_task<T> make_nothrow_task(Awaitable awaitable CORO_AWAIT_ELIDABLE_ARG) {
  co_return co_await std::move(awaitable);
}

}  // namespace coro

#include "coro/detail/core/task.inl"

#endif  // CORO_CORE_TASK_H
