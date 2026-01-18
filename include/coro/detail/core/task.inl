#ifndef CORO_DETAIL_CORE_TASK_INL
#define CORO_DETAIL_CORE_TASK_INL

#include <concepts>
#include <coroutine>
#include <exception>
#include <memory>

#include "coro/defs.h"

namespace coro {

namespace detail {

template <typename T>
template <std::derived_from<promise_base<T>> Promise>
CORO_FUNC std::coroutine_handle<> final_awaiter<T>::await_suspend(
    std::coroutine_handle<Promise> coro) const noexcept {
  return coro.promise().continuation_;
}

template <typename T>
CORO_FUNC void promise_base<T>::set_continuation(
    const std::coroutine_handle<> continuation) noexcept {
  continuation_ = continuation;
}

}  // namespace detail

template <typename T>
CORO_INLINE promise<T>::~promise() {
  switch (result_type_) {
    case result_type::value:
      value_.~T();
      break;
    case result_type::exception:
      exception_ptr_.~exception_ptr();
      break;
    default:
      break;
  }
}

template <typename T>
CORO_FUNC task<T> promise<T>::get_return_object() noexcept {
  return task<T>{std::coroutine_handle<promise>::from_promise(*this)};
}

template <typename T>
CORO_FUNC void promise<T>::unhandled_exception() noexcept {
  ::new (static_cast<void *>(std::addressof(exception_ptr_)))
      std::exception_ptr(std::current_exception());
  result_type_ = result_type::exception;
}

template <typename T>
template <typename Value>
  requires std::convertible_to<Value &&, T>
CORO_FUNC void promise<T>::return_value(Value &&value) noexcept(
    std::is_nothrow_constructible_v<T, Value &&>) {
  ::new (static_cast<void *>(std::addressof(value_)))
      T(std::forward<Value>(value));
  result_type_ = result_type::value;
}

template <typename T>
CORO_INLINE T &promise<T>::result() & {
  if (result_type_ == result_type::exception) [[unlikely]] {
    std::rethrow_exception(exception_ptr_);
  }
  return value_;
}

template <typename T>
CORO_INLINE promise<T>::rvalue_type promise<T>::result() && {
  if (result_type_ == result_type::exception) [[unlikely]] {
    std::rethrow_exception(exception_ptr_);
  }
  return std::move(value_);
}

CORO_FUNC task<> promise<void>::get_return_object() noexcept {
  return task{std::coroutine_handle<promise>::from_promise(*this)};
}

CORO_FUNC void promise<void>::unhandled_exception() noexcept {
  exception_ptr_ = std::current_exception();
}

CORO_INLINE void promise<void>::result() const {
  if (exception_ptr_) [[unlikely]] {
    std::rethrow_exception(exception_ptr_);
  }
}

template <typename T>
CORO_FUNC task<T &> promise<T &>::get_return_object() noexcept {
  return task<T &>{std::coroutine_handle<promise>::from_promise(*this)};
}

template <typename T>
CORO_FUNC void promise<T &>::unhandled_exception() noexcept {
  exception_ptr_ = std::current_exception();
}

template <typename T>
CORO_FUNC void promise<T &>::return_value(T &value) noexcept {
  value_ptr_ = std::addressof(value);
}

template <typename T>
CORO_INLINE T &promise<T &>::result() & {
  if (exception_ptr_) [[unlikely]] {
    std::rethrow_exception(exception_ptr_);
  }
  return *value_ptr_;
}

template <typename T>
struct task<T>::awaiter_base {
  explicit awaiter_base(std::coroutine_handle<promise_type> h) noexcept
      : coro(h) {}

  [[nodiscard]] bool await_ready() const noexcept {
    return !coro || coro.done();
  }

  std::coroutine_handle<> await_suspend(std::coroutine_handle<> h) noexcept {
    coro.promise().set_continuation(h);
    return coro;
  }

  std::coroutine_handle<promise_type> coro;
};

template <typename T>
CORO_INLINE task<T>::~task() {
  if (coro_) {
    coro_.destroy();
  }
}

template <typename T>
CORO_INLINE task<T>::task(task &&rhs) noexcept
    : coro_(std::exchange(rhs.coro_, {})) {}

template <typename T>
CORO_INLINE task<T> &task<T>::operator=(task &&rhs) noexcept {
  if (this != std::addressof(rhs)) {
    if (coro_) {
      coro_.destroy();
    }
    coro_ = std::exchange(rhs.coro_, {});
  }
  return *this;
}

template <typename T>
CORO_FUNC bool task<T>::is_ready() const noexcept {
  return !coro_ || coro_.done();
}

template <typename T>
CORO_INLINE auto task<T>::operator co_await() const & {
  struct awaiter : awaiter_base {
    using awaiter_base::awaiter_base;

    decltype(auto) await_resume() {
      if (!this->coro) {
        throw detail::broken_promise{};
      }
      return this->coro.promise().result();
    }
  };

  return awaiter{coro_};
}

template <typename T>
CORO_INLINE auto task<T>::operator co_await() const && {
  struct awaiter : awaiter_base {
    using awaiter_base::awaiter_base;
    decltype(auto) await_resume() {
      if (!this->coro) {
        throw detail::broken_promise{};
      }
      return std::move(this->coro.promise()).result();
    }
  };

  return awaiter{coro_};
}

template <typename T>
CORO_FUNC std::coroutine_handle<typename task<T>::promise_type>
task<T>::get_handle() noexcept {
  return coro_;
}

}  // namespace coro

#endif  // CORO_DETAIL_CORE_TASK_INL
