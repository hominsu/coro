#ifndef CORO_CORE_SYNC_WAIT_H
#define CORO_CORE_SYNC_WAIT_H

#include <concepts>
#include <coroutine>
#include <type_traits>
#include <utility>

#include "coro/defs.h"
#include "coro/type_traits.h"
#include "coro/utils/coro_holder.h"
#include "coro/utils/coro_result.h"
#include "sync_manual_reset_event.h"

namespace coro {

namespace _sync_wait_task {

template <typename T, bool nothrow>
struct return_void {
  struct type : utils::result<T, nothrow>::type {
    void return_void() noexcept { CORO_ASSERT(false); }
  };
};

template <bool nothrow>
struct return_void<void, nothrow> {
  struct type : utils::result<void, nothrow>::type {
    void return_void() noexcept { this->set_value(); }
  };
};

template <typename T, typename Derived>
class promise_base;

template <typename T>
struct final_awaiter {
  constexpr bool await_ready() const noexcept { return false; }
  constexpr void await_resume() const noexcept {}

  template <typename Promise>
    requires std::derived_from<Promise, promise_base<T, Promise>>
  void await_suspend(std::coroutine_handle<Promise> coro) const noexcept;
};

template <typename T, typename Derived>
class promise_base {
  friend struct final_awaiter<T>;

 public:
  promise_base() noexcept {
    static_assert(std::derived_from<Derived, promise_base>,
                  "Derived must inherit from promise_base.");
  }

  constexpr std::suspend_always initial_suspend() const noexcept { return {}; }
  constexpr final_awaiter<T> final_suspend() const noexcept { return {}; }

  void start(sync_manual_reset_event& event);

  std::coroutine_handle<Derived> get_return_object() noexcept;

 private:
  sync_manual_reset_event* event_{nullptr};
};

template <typename T, bool nothrow>
class promise final : public promise_base<T, promise<T, nothrow>>,
                      public return_void<T, nothrow>::type {
 public:
  template <typename Value = T>
    requires std::convertible_to<Value, T> && std::constructible_from<T, Value>
  final_awaiter<T> yield_value(Value&& value) noexcept(
      nothrow || std::is_nothrow_constructible_v<T, Value>);
};

template <bool nothrow>
class promise<void, nothrow> final
    : public promise_base<void, promise<void, nothrow>>,
      public return_void<void, nothrow>::type {};

template <typename T, bool nothrow>
struct sync_wait_task final {
  class [[nodiscard]] type;
};

template <typename T, bool nothrow>
class sync_wait_task<T, nothrow>::type final
    : public utils::coro_holder<promise<T, nothrow>> {
 public:
  using value_type = T;
  using promise_type = promise<value_type, nothrow>;

  type() noexcept = default;
  type(std::coroutine_handle<promise_type> h) noexcept
      : utils::coro_holder<promise_type>(h) {}

  void start(sync_manual_reset_event& event) noexcept;

  decltype(auto) result() const&;
  decltype(auto) result() const&&;
};

template <bool nothrow, typename Awaitable,
          typename T = awaiter_result_t<Awaitable&&>>
  requires is_awaitable<Awaitable&&>
sync_wait_task<T, nothrow>::type _make_sync_wait_task(Awaitable&& awaitable) {
  if constexpr (std::is_same_v<void, T>) {
    co_await std::forward<Awaitable>(awaitable);
  } else {
    co_yield co_await std::forward<Awaitable>(awaitable);
  }
}

}  // namespace _sync_wait_task

template <typename T = void>
using sync_wait_task = _sync_wait_task::sync_wait_task<T, false>::type;

template <typename T = void>
using nothrow_sync_wait_task = _sync_wait_task::sync_wait_task<T, true>::type;

template <typename Awaitable, typename T = awaiter_result_t<Awaitable&&>>
  requires is_awaitable<Awaitable&&>
sync_wait_task<T> make_sync_wait_task(Awaitable&& awaitable) {
  return _sync_wait_task::_make_sync_wait_task<false>(
      std::forward<Awaitable>(awaitable));
}

template <typename Awaitable, typename T = awaiter_result_t<Awaitable&&>>
  requires is_awaitable<Awaitable&&>
nothrow_sync_wait_task<T> make_nothrow_sync_wait_task(Awaitable&& awaitable) {
  return _sync_wait_task::_make_sync_wait_task<true>(
      std::forward<Awaitable>(awaitable));
}

template <typename Awaitable>
  requires is_awaitable<Awaitable&&>
awaiter_result_t<Awaitable&&> sync_wait(Awaitable&& awaitable) {
  auto task = coro::make_sync_wait_task(std::forward<Awaitable>(awaitable));
  sync_manual_reset_event event;
  task.start(event);
  event.wait();
  return std::move(task).result();
}

}  // namespace coro

#include "coro/detail/core/sync_wait.inl"

#endif  // CORO_CORE_SYNC_WAIT_H
