#ifndef CORO_CORE_TASK_H
#define CORO_CORE_TASK_H

#include <concepts>
#include <coroutine>
#include <exception>
#include <stdexcept>

#include "coro/utils/box.h"
#include "coro/utils/expected.h"

namespace coro {

namespace detail {

class broken_promise : public std::logic_error {
 public:
  broken_promise() : std::logic_error("broken promise") {}
};

template <typename T, bool nothrow>
struct result_t final {
  struct type;
};

template <typename T>
struct result_t<T, true> final {
  struct type {
    utils::box<T> res;

    void unhandled_exception() noexcept;

    decltype(auto) result() noexcept;

    template <typename... Args>
    void set_value(Args &&...args) noexcept;
  };
};

template <typename T>
struct result_t<T, false> final {
  struct type {
    using result_type = utils::expected<T>::result_type;
    utils::expected<T> res;

    void unhandled_exception();

    decltype(auto) result();

    template <typename... Args>
    void set_value(Args &&...args) noexcept(
        std::is_nothrow_constructible_v<T, Args...>);
  };
};

template <typename T, bool nothrow>
struct return_value_or_void {
  struct type : result_t<T, nothrow>::type {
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
  struct type : result_t<void, nothrow>::type {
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
class task<T, nothrow>::type {
  struct awaiter_base;

 public:
  using promise_type = promise<T, nothrow>;
  using value_type = T;

  type() noexcept = default;
  explicit type(std::coroutine_handle<promise_type> h) noexcept : coro_(h) {}

  ~type();

  type(const type &) = delete;
  type &operator=(const type &) = delete;

  type(type &&rhs) noexcept;
  type &operator=(type &&rhs) noexcept;

  [[nodiscard]] bool is_ready() const noexcept;

  auto operator co_await() const &;
  auto operator co_await() const &&;

  std::coroutine_handle<promise_type> get_handle() noexcept;

 private:
  std::coroutine_handle<promise_type> coro_;
};

}  // namespace detail

template <typename T = void>
using task = typename detail::task<T, false>::type;

template <typename T = void>
using nothrow_task = typename detail::task<T, true>::type;

}  // namespace coro

#include "coro/detail/core/task.inl"

#endif  // CORO_CORE_TASK_H
