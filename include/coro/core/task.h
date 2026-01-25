#ifndef CORO_CORE_TASK_H
#define CORO_CORE_TASK_H

#include <concepts>
#include <coroutine>
#include <exception>
#include <stdexcept>

#include "box.h"

namespace coro {

namespace detail {

class broken_promise : public std::logic_error {
 public:
  broken_promise() : std::logic_error("broken promise") {}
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

}  // namespace detail

template <typename T>
class task;

template <typename T>
class promise final : public detail::promise_base<T> {
  enum class result_type { empty, value, exception };

  using rvalue_type =
      std::conditional_t<std::is_arithmetic_v<T> || std::is_pointer_v<T>, T,
                         T &&>;

 public:
  promise() noexcept {}
  ~promise();

  task<T> get_return_object() noexcept;

  void unhandled_exception() noexcept;

  template <typename Value>
    requires std::convertible_to<Value &&, T>
  void return_value(Value &&value) noexcept(
      std::is_nothrow_constructible_v<T, Value &&>);

  T &result() &;
  rvalue_type result() &&;

 private:
  result_type result_type_{result_type::empty};

  union {
    T value_;
    std::exception_ptr exception_ptr_;
  };
};

template <>
class promise<void> final : public detail::promise_base<void> {
 public:
  promise() noexcept = default;
  ~promise() noexcept = default;

  task<void> get_return_object() noexcept;

  void unhandled_exception() noexcept;

  constexpr void return_void() const noexcept {}

  void result() const;

 private:
  std::exception_ptr exception_ptr_{nullptr};
};

template <typename T>
class promise<T &> final : public detail::promise_base<T &> {
 public:
  promise() noexcept = default;
  ~promise() noexcept = default;

  task<T &> get_return_object() noexcept;

  void unhandled_exception() noexcept;

  void return_value(T &value) noexcept;

  T &result() &;

 private:
  T *value_ptr_{nullptr};
  std::exception_ptr exception_ptr_{nullptr};
};

template <typename T = void>
class task {
  struct awaiter_base;

 public:
  using promise_type = promise<T>;
  using value_type = T;

  task() noexcept = default;
  explicit task(std::coroutine_handle<promise_type> h) noexcept : coro_(h) {}

  ~task();

  task(const task &) = delete;
  task &operator=(const task &) = delete;

  task(task &&rhs) noexcept;
  task &operator=(task &&rhs) noexcept;

  [[nodiscard]] bool is_ready() const noexcept;

  auto operator co_await() const &;
  auto operator co_await() const &&;

  std::coroutine_handle<promise_type> get_handle() noexcept;

 private:
  std::coroutine_handle<promise_type> coro_;
};

namespace _task {

template <typename T, bool nothrow>
struct _task final {
  struct [[nodiscard]] type;
};

template <typename T, bool nothrow>
struct _task<T, nothrow>::type {};

}  // namespace _task

}  // namespace coro

#include "coro/detail/core/task.inl"

#endif  // CORO_CORE_TASK_H
