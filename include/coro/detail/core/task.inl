#ifndef CORO_DETAIL_CORE_TASK_INL
#define CORO_DETAIL_CORE_TASK_INL

#include <concepts>
#include <coroutine>
#include <utility>

#include "coro/defs.h"
#include "coro/utils/broken_promise.h"

namespace coro::_task {

template <typename T>
template <typename Promise>
  requires std::derived_from<Promise, promise_base<T>>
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
  return !this->coro_ || this->coro_.done();
}

template <typename T, bool nothrow>
CORO_INLINE auto task<T, nothrow>::type::operator co_await() const& {
  struct awaiter : awaiter_base {
    using awaiter_base::awaiter_base;

    decltype(auto) await_resume() {
      if (!this->coro) {
        throw utils::broken_promise{};
      }
      return this->coro.promise().result();
    }
  };

  return awaiter{this->coro_};
}

template <typename T, bool nothrow>
CORO_INLINE auto task<T, nothrow>::type::operator co_await() const&& {
  struct awaiter : awaiter_base {
    using awaiter_base::awaiter_base;
    decltype(auto) await_resume() {
      if (!this->coro) {
        throw utils::broken_promise{};
      }
      return std::move(this->coro.promise()).result();
    }
  };

  return awaiter{this->coro_};
}

template <typename T, bool nothrow>
CORO_FUNC std::coroutine_handle<typename task<T, nothrow>::type::promise_type>
task<T, nothrow>::type::get_handle() noexcept {
  return this->coro_;
}

}  // namespace coro::_task

#endif  // CORO_DETAIL_CORE_TASK_INL
