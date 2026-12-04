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
  const auto c = coro.promise().continuation_;
  return c ? c : std::noop_coroutine();
}

template <typename T>
CORO_FUNC void promise_base<T>::set_continuation(
    const std::coroutine_handle<> continuation) noexcept {
  CORO_ASSERT(!continuation_);
  continuation_ = continuation;
}

template <typename T, bool nothrow>
CORO_FUNC task<T, nothrow>::type
promise<T, nothrow>::get_return_object() noexcept {
  return task{std::coroutine_handle<promise>::from_promise(*this)};
}

template <typename T, bool nothrow>
template <bool rvalue>
class task<T, nothrow>::type::awaiter {
 public:
  explicit awaiter(std::coroutine_handle<promise_type> h) noexcept : coro_(h) {}

  [[nodiscard]] bool await_ready() const noexcept {
    return !coro_ || coro_.done();
  }

  std::coroutine_handle<> await_suspend(std::coroutine_handle<> h) noexcept {
    coro_.promise().set_continuation(h);
    return coro_;
  }

  decltype(auto) await_resume() {
    if (!coro_) {
      throw utils::broken_promise{};
    }
    if constexpr (rvalue) {
      return std::move(coro_.promise()).result();
    } else {
      return coro_.promise().result();
    }
  }

 private:
  std::coroutine_handle<promise_type> coro_;
};

template <typename T, bool nothrow>
CORO_FUNC bool task<T, nothrow>::type::is_ready() const noexcept {
  return !this->coro_ || this->coro_.done();
}

template <typename T, bool nothrow>
CORO_FUNC std::coroutine_handle<typename task<T, nothrow>::type::promise_type>
task<T, nothrow>::type::get_handle() noexcept {
  return this->coro_;
}

}  // namespace coro::_task

#endif  // CORO_DETAIL_CORE_TASK_INL
