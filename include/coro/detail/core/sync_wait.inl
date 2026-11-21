#ifndef CORO_DETAIL_CORE_SYNC_WAIT_INL
#define CORO_DETAIL_CORE_SYNC_WAIT_INL

#include <concepts>
#include <coroutine>
#include <type_traits>
#include <utility>

#include "coro/defs.h"

namespace coro::_sync_wait_task {

template <typename T>
template <typename Promise>
  requires std::derived_from<Promise, promise_base<T, Promise>>
CORO_FUNC void final_awaiter<T>::await_suspend(
    std::coroutine_handle<Promise> coro) const noexcept {
  coro.promise().event_->set();
}

template <typename T, typename Derived>
CORO_INLINE void promise_base<T, Derived>::start(
    sync_manual_reset_event& event) {
  event_ = &event;
  get_return_object().resume();
}

template <typename T, typename Derived>
CORO_FUNC std::coroutine_handle<Derived>
promise_base<T, Derived>::get_return_object() noexcept {
  return std::coroutine_handle<Derived>::from_promise(
      static_cast<Derived&>(*this));
}

// Not CORO_FUNC: its nothrow attribute makes GCC drop the landing pad, so a
// throw while constructing T calls terminate instead of unhandled_exception.
template <typename T, bool nothrow>
template <typename Value>
  requires std::convertible_to<Value, T> && std::constructible_from<T, Value>
CORO_INLINE final_awaiter<T> promise<T, nothrow>::yield_value(
    Value&& value) noexcept(nothrow ||
                            std::is_nothrow_constructible_v<T, Value>) {
  this->set_value(std::forward<Value>(value));
  return this->final_suspend();
}

template <typename T, bool nothrow>
CORO_FUNC void sync_wait_task<T, nothrow>::type::start(
    sync_manual_reset_event& event) noexcept {
  this->coro.promise().start(event);
}

template <typename T, bool nothrow>
CORO_INLINE decltype(auto) sync_wait_task<T, nothrow>::type::result() const& {
  return this->coro.promise().result();
}

template <typename T, bool nothrow>
CORO_INLINE decltype(auto) sync_wait_task<T, nothrow>::type::result() const&& {
  return std::move(this->coro.promise()).result();
}

}  // namespace coro::_sync_wait_task

#endif  // CORO_DETAIL_CORE_SYNC_WAIT_INL
