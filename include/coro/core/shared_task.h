#ifndef CORO_CORE_SHARED_TASK_H
#define CORO_CORE_SHARED_TASK_H

#include <atomic>
#include <concepts>
#include <coroutine>
#include <utility>

#include "coro/type_traits.h"
#include "coro/utils/return_value_or_void.h"

namespace coro {

namespace _shared_task {

struct waiter;

template <typename T>
class promise_base;

template <typename T>
struct final_awaiter {
  constexpr bool await_ready() const noexcept { return false; }
  constexpr void await_resume() const noexcept {}

  template <std::derived_from<promise_base<T>> Promise>
  void await_suspend(std::coroutine_handle<Promise> coro) noexcept;
};

template <typename T>
class promise_base {
  friend struct final_awaiter<T>;

 public:
  promise_base() noexcept : ref_cnt_(1), waiters_(&this->waiters_) {}

  constexpr std::suspend_always initial_suspend() const noexcept { return {}; }
  constexpr final_awaiter<T> final_suspend() const noexcept { return {}; }

  bool is_ready() const noexcept;
  void add_ref() noexcept;
  bool try_detach() noexcept;
  bool try_await(waiter* waiter, std::coroutine_handle<> h);

 private:
  std::atomic<std::uint32_t> ref_cnt_;

  /*
   * nullptr:           indicates started, no waiters
   * this:              indicates value is ready
   * &this->m_waiters:  indicates coroutine not started
   */
  std::atomic<void*> waiters_;
};

template <typename T, bool nothrow>
struct shared_task final {
  class [[nodiscard]] type;
};

template <typename T, bool nothrow>
struct promise final : promise_base<T>,
                       utils::return_value_or_void<T, nothrow, true> {
  using shared_task = shared_task<T, nothrow>::type;

  shared_task get_return_object() noexcept;
};

template <typename T, bool nothrow>
class shared_task<T, nothrow>::type final {
  struct awaiter_base;

  template <typename U>
  friend bool operator==(const shared_task<U, nothrow>::type&,
                         const shared_task<U, nothrow>::type&) noexcept;

 public:
  using promise_type = promise<T, nothrow>;
  using value_type = T;

  type() noexcept : coro_(nullptr) {}
  explicit type(std::coroutine_handle<promise_type> h) noexcept : coro_(h) {}

  ~type() { destroy(); }

  type(type&& rhs) noexcept;
  type(const type& lhs) noexcept;

  type& operator=(type&& rhs) noexcept;
  type& operator=(const type& lhs) noexcept;

  void swap(type& lhs) noexcept;

  [[nodiscard]] bool is_ready() const noexcept;
  [[nodiscard]] auto when_ready() const noexcept;

  auto operator co_await() const;

 private:
  void destroy() noexcept;

 private:
  std::coroutine_handle<promise_type> coro_;
};

template <typename T, bool nothrow>
bool operator==(const typename shared_task<T, nothrow>::type& lhs,
                const typename shared_task<T, nothrow>::type& rhs) noexcept {
  return lhs.coro_ == rhs.coro_;
}

template <typename T, bool nothrow>
bool operator!=(const typename shared_task<T, nothrow>::type& lhs,
                const typename shared_task<T, nothrow>::type& rhs) noexcept {
  return !(lhs == rhs);
}

template <typename T, bool nothrow>
void swap(typename shared_task<T, nothrow>::type& a,
          typename shared_task<T, nothrow>::type& b) noexcept {
  a.swap(b);
}

}  // namespace _shared_task

template <typename T = void>
using shared_task = _shared_task::shared_task<T, false>::type;

template <typename T = void>
using nothrow_shared_task = _shared_task::shared_task<T, true>::type;

template <typename Awaitable,
          typename T = remove_rvalue_reference_t<awaiter_result_t<Awaitable>>>
  requires is_awaitable<Awaitable>
shared_task<T> make_shared_task(Awaitable awaitable) {
  co_return co_await std::move(awaitable);
}

template <typename Awaitable,
          typename T = remove_rvalue_reference_t<awaiter_result_t<Awaitable>>>
  requires is_awaitable<Awaitable>
nothrow_shared_task<T> make_nothrow_shared_task(Awaitable awaitable) {
  co_return co_await std::move(awaitable);
}

}  // namespace coro

#include "coro/detail/core/shared_task.inl"

#endif  // CORO_CORE_SHARED_TASK_H
