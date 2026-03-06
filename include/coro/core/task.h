#ifndef CORO_CORE_TASK_H
#define CORO_CORE_TASK_H

#include <concepts>
#include <coroutine>
#include <stdexcept>
#include <type_traits>
#include <utility>

#include "coro/type_traits.h"
#include "coro/utils/coro_holder.h"
#include "coro/utils/coro_result.h"

namespace coro {

namespace _task {

class broken_promise final : public std::logic_error {
 public:
  broken_promise() : std::logic_error("broken promise") {}
};

template <typename T, bool nothrow>
struct return_value_or_void {
  struct type : utils::result<T, nothrow>::type {
    template <typename Value = T>
      requires std::convertible_to<Value, T> &&
               std::constructible_from<T, Value>
    void return_value(Value &&value) noexcept(
        std::is_nothrow_constructible_v<T, Value>) {
      this->set_value(std::forward<Value>(value));
    }
  };
};

template <bool nothrow>
struct return_value_or_void<void, nothrow> {
  struct type : utils::result<void, nothrow>::type {
    void return_void() noexcept { this->set_value(); }
  };
};

template <typename T>
class promise_base;

template <typename T>
struct final_awaiter {
  constexpr bool await_ready() const noexcept { return false; }
  constexpr void await_resume() const noexcept {}

  template <std::derived_from<promise_base<T>> Promise>
  std::coroutine_handle<> await_suspend(
      std::coroutine_handle<Promise> coro) const noexcept;
};

template <typename T>
class promise_base {
  friend struct final_awaiter<T>;

 public:
  promise_base() noexcept = default;

  promise_base(const promise_base &) = delete;
  promise_base(promise_base &&) = delete;
  promise_base &operator=(const promise_base &) = delete;
  promise_base &operator=(promise_base &&) = delete;

  constexpr std::suspend_always initial_suspend() const noexcept { return {}; }
  constexpr final_awaiter<T> final_suspend() const noexcept { return {}; }

  void set_continuation(std::coroutine_handle<> continuation) noexcept;

 private:
  std::coroutine_handle<> continuation_{std::noop_coroutine()};
};

template <typename T, bool nothrow>
struct task final {
  class [[nodiscard]] type;
};

template <typename T, bool nothrow>
struct promise final : promise_base<T>, return_value_or_void<T, nothrow>::type {
  using task = task<T, nothrow>::type;

  task get_return_object() noexcept;
};

template <typename T, bool nothrow>
class task<T, nothrow>::type final
    : public utils::coro_holder<promise<T, nothrow>> {
  struct awaiter_base;

 public:
  using promise_type = promise<T, nothrow>;
  using value_type = T;

  type() noexcept = default;
  explicit type(std::coroutine_handle<promise_type> h) noexcept
      : utils::coro_holder<promise_type>(h) {}

  [[nodiscard]] bool is_ready() const noexcept;

  auto operator co_await() const &;
  auto operator co_await() const &&;

  std::coroutine_handle<promise_type> get_handle() noexcept;
};

}  // namespace _task

template <typename T = void>
using task = _task::task<T, false>::type;

template <typename T = void>
using nothrow_task = _task::task<T, true>::type;

template <typename Awaitable,
          typename T = remove_rvalue_reference_t<awaiter_result_t<Awaitable>>>
  requires is_awaitable<Awaitable> && (!std::is_reference_v<Awaitable>)
task<T> make_task(Awaitable awaitable) {
  co_return co_await std::move(awaitable);
}

template <typename Awaitable,
          typename T = remove_rvalue_reference_t<awaiter_result_t<Awaitable>>>
  requires is_awaitable<Awaitable> && (!std::is_reference_v<Awaitable>)
nothrow_task<T> make_nothrow_task(Awaitable awaitable) {
  co_return co_await std::move(awaitable);
}

}  // namespace coro

#include "coro/detail/core/task.inl"

#endif  // CORO_CORE_TASK_H
