#ifndef CORO_CORE_SYNC_WAIT_H
#define CORO_CORE_SYNC_WAIT_H

#include <concepts>
#include <coroutine>
#include <type_traits>
#include <utility>

#include "coro/defs.h"
#include "coro/type_traits.h"
#include "coro/utils/awaitable_holder.h"
#include "coro/utils/coro_holder.h"
#include "coro/utils/coro_result.h"
#include "coro/utils/slot.h"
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

}  // namespace _sync_wait_task

template <typename T = void>
using sync_wait_task = _sync_wait_task::sync_wait_task<T, false>::type;

template <typename T = void>
using nothrow_sync_wait_task = _sync_wait_task::sync_wait_task<T, true>::type;

namespace _sync_wait_task {

template <typename Storage>
class awaitable_holder final {
 public:
  using storage_type = Storage;

  template <typename Awaitable>
    requires std::constructible_from<storage_type, Awaitable&&>
  explicit awaitable_holder(Awaitable&& awaitable) noexcept(
      std::is_nothrow_constructible_v<storage_type, Awaitable&&>) {
    storage_.construct(std::forward<Awaitable>(awaitable));
    has_value_ = true;
  }

  awaitable_holder(const awaitable_holder&) = delete;
  awaitable_holder& operator=(const awaitable_holder&) = delete;
  awaitable_holder& operator=(awaitable_holder&&) = delete;

  awaitable_holder(awaitable_holder&& other) noexcept(
      std::is_nothrow_constructible_v<
          storage_type, decltype(std::declval<awaitable_holder&>().get())>) {
    storage_.construct(std::move(other).get());
    has_value_ = true;
  }

  ~awaitable_holder() {
    if (has_value_) {
      storage_.destruct();
    }
  }

  decltype(auto) get() noexcept {
    if constexpr (std::is_reference_v<storage_type>) {
      return storage_.get();
    } else {
      return std::move(storage_).get();
    }
  }

 private:
  utils::slot<storage_type> storage_;
  bool has_value_{false};
};

template <typename Awaitable>
using task_holder_t =
    std::conditional_t<std::is_lvalue_reference_v<Awaitable>,
                       awaitable_holder<std::remove_reference_t<Awaitable>&>,
                       awaitable_holder<std::remove_reference_t<Awaitable>>>;

template <typename Awaitable>
using sync_wait_holder_t =
    std::conditional_t<std::is_lvalue_reference_v<Awaitable>,
                       awaitable_holder<std::remove_reference_t<Awaitable>&>,
                       awaitable_holder<std::remove_reference_t<Awaitable>&&>>;

template <typename Holder>
using holder_awaitable_t = decltype(std::declval<Holder&>().get());

template <typename Holder>
using holder_result_t = awaiter_result_t<holder_awaitable_t<Holder>>;

template <typename Holder, typename T = holder_result_t<Holder>>
  requires is_awaitable<holder_awaitable_t<Holder>>
coro::sync_wait_task<T> make_sync_wait_task_impl(Holder holder) {
  if constexpr (std::is_same_v<void, T>) {
    co_await holder.get();
  } else {
    co_yield co_await holder.get();
  }
}

template <typename Awaitable>
task_holder_t<Awaitable&&> make_task_holder(Awaitable&& awaitable) {
  return task_holder_t<Awaitable&&>{std::forward<Awaitable>(awaitable)};
}

template <typename Awaitable>
sync_wait_holder_t<Awaitable&&> make_sync_wait_holder(Awaitable&& awaitable) {
  return sync_wait_holder_t<Awaitable&&>{std::forward<Awaitable>(awaitable)};
}

template <typename Holder, typename T = holder_result_t<Holder>>
T sync_wait_impl(Holder holder) {
  auto task = make_sync_wait_task_impl(std::move(holder));
  sync_manual_reset_event event;
  task.start(event);
  event.wait();

  if constexpr (std::is_lvalue_reference_v<T>) {
    return task.result();
  } else {
    return std::move(task).result();
  }
}

}  // namespace _sync_wait_task

template <typename Awaitable>
  requires is_awaitable<Awaitable&&>
auto make_sync_wait_task(Awaitable&& awaitable) {
  return _sync_wait_task::make_sync_wait_task_impl(
      _sync_wait_task::make_task_holder(std::forward<Awaitable>(awaitable)));
}

template <typename Awaitable,
          typename T = _sync_wait_task::holder_result_t<
              _sync_wait_task::sync_wait_holder_t<Awaitable&&>>>
  requires is_awaitable<Awaitable&&>
T sync_wait(Awaitable&& awaitable) {
  return _sync_wait_task::sync_wait_impl(_sync_wait_task::make_sync_wait_holder(
      std::forward<Awaitable>(awaitable)));
}

}  // namespace coro

#include "coro/detail/core/sync_wait.inl"

#endif  // CORO_CORE_SYNC_WAIT_H
