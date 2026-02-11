#ifndef CORO_DETAIL_CORE_TASK_INL
#define CORO_DETAIL_CORE_TASK_INL

#include <concepts>
#include <coroutine>
#include <memory>
#include <type_traits>
#include <utility>

#include "coro/defs.h"

namespace coro::detail {

template <typename T, bool nothrow>
CORO_INLINE void result<T, nothrow>::type::unhandled_exception() noexcept {
  if constexpr (nothrow) {
    std::terminate();
  } else {
    res.reset();
    utils::box_emplace(res.exception_ptr, std::current_exception());
    res.type = result_type::exception;
  }
}

template <typename T, bool nothrow>
CORO_INLINE decltype(auto) result<T, nothrow>::type::result() & noexcept(
    nothrow) {
  if constexpr (!nothrow) {
    if (res.type == result_type::exception) {
      std::rethrow_exception(res.exception_ptr.get());
    }
  }

  CORO_ASSERT(res.type == result_type::value);
  return res.value.get();
}

template <typename T, bool nothrow>
CORO_INLINE decltype(auto) result<T, nothrow>::type::result() && noexcept(
    nothrow) {
  if constexpr (!nothrow) {
    if (res.type == result_type::exception) {
      std::rethrow_exception(res.exception_ptr.get());
    }
  }

  CORO_ASSERT(res.type == result_type::value);
  return std::move(res.value).get();
}

template <typename T, bool nothrow>
template <typename... Args>
CORO_INLINE void result<T, nothrow>::type::set_value(Args &&...args) noexcept(
    nothrow || std::is_nothrow_constructible_v<T, Args...>) {
  res.reset();
  utils::box_emplace(res.value, std::forward<Args>(args)...);
  res.type = result_type::value;
}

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

template <typename T, bool nothrow>
CORO_FUNC task<T, nothrow>::type
promise<T, nothrow>::get_return_object() noexcept {
  return task{std::coroutine_handle<promise>::from_promise(*this)};
}

template <typename T, bool nothrow>
CORO_FUNC coro_holder<T, nothrow>::coro_holder(
    std::coroutine_handle<promise_type> h) noexcept
    : coro(h) {}

template <typename T, bool nothrow>
CORO_INLINE coro_holder<T, nothrow>::~coro_holder() {
  if (coro) {
    coro.destroy();
  }
}

template <typename T, bool nothrow>
CORO_FUNC coro_holder<T, nothrow>::coro_holder(coro_holder &&rhs) noexcept
    : coro(std::exchange(rhs.coro, {})) {}

template <typename T, bool nothrow>
CORO_FUNC coro_holder<T, nothrow> &coro_holder<T, nothrow>::operator=(
    coro_holder &&rhs) noexcept {
  if (this != std::addressof(rhs)) {
    if (coro) {
      coro.destroy();
    }
    coro = std::exchange(rhs.coro, {});
  }
  return *this;
}

template <typename T, bool nothrow>
struct task<T, nothrow>::type::awaiter_base {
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

template <typename T, bool nothrow>
CORO_FUNC bool task<T, nothrow>::type::is_ready() const noexcept {
  return !this->coro || this->coro.done();
}

template <typename T, bool nothrow>
CORO_INLINE auto task<T, nothrow>::type::operator co_await() const & {
  struct awaiter : awaiter_base {
    using awaiter_base::awaiter_base;

    decltype(auto) await_resume() {
      if (!this->coro) {
        throw broken_promise{};
      }
      return this->coro.promise().result();
    }
  };

  return awaiter{this->coro};
}

template <typename T, bool nothrow>
CORO_INLINE auto task<T, nothrow>::type::operator co_await() const && {
  struct awaiter : awaiter_base {
    using awaiter_base::awaiter_base;
    decltype(auto) await_resume() {
      if (!this->coro) {
        throw broken_promise{};
      }
      return std::move(this->coro.promise()).result();
    }
  };

  return awaiter{this->coro};
}

template <typename T, bool nothrow>
CORO_FUNC std::coroutine_handle<typename task<T, nothrow>::type::promise_type>
task<T, nothrow>::type::get_handle() noexcept {
  return this->coro;
}

}  // namespace coro::detail

#endif  // CORO_DETAIL_CORE_TASK_INL
