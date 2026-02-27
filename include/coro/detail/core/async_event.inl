#ifndef CORO_DETAIL_CORE_ASYNC_EVENT_INL
#define CORO_DETAIL_CORE_ASYNC_EVENT_INL

#include <atomic>
#include <coroutine>

#include "coro/core/async_event.h"
#include "coro/defs.h"

namespace coro {

class async_manual_reset_event::awaiter {
  friend class async_manual_reset_event;

 public:
  awaiter(const async_manual_reset_event &event) noexcept : event_(event) {}

  bool await_ready() const noexcept { return event_.is_set(); }

  bool await_suspend(std::coroutine_handle<> awaiting_coroutine) noexcept {
    const void *const set_state = &event_;

    awaiting_coroutine_ = awaiting_coroutine;

    void *old_val = event_.state_.load(std::memory_order_acquire);
    do {
      if (old_val == set_state) {
        return false;
      }
      next_ = static_cast<awaiter *>(old_val);
    } while (!event_.state_.compare_exchange_weak(
        old_val, this, std::memory_order_release, std::memory_order_acquire));

    return true;
  }

  void await_resume() noexcept {}

 private:
  const async_manual_reset_event &event_;
  std::coroutine_handle<> awaiting_coroutine_;
  awaiter *next_;
};

CORO_FUNC bool async_manual_reset_event::is_set() const noexcept {
  return state_.load(std::memory_order_acquire) == this;
}

CORO_FUNC void async_manual_reset_event::reset() noexcept {
  void *old_val = this;
  state_.compare_exchange_strong(old_val, nullptr, std::memory_order_acquire);
}

CORO_INLINE async_manual_reset_event::awaiter
    async_manual_reset_event::operator co_await() const noexcept {
  return awaiter{*this};
}

CORO_FUNC void async_manual_reset_event::set() noexcept {
  void *old_val = state_.exchange(this, std::memory_order_acq_rel);
  if (old_val != this) {
    auto *waiters = static_cast<awaiter *>(old_val);
    while (waiters != nullptr) {
      auto *next = waiters->next_;
      waiters->awaiting_coroutine_.resume();
      waiters = next;
    }
  }
}

}  // namespace coro

#endif  // CORO_DETAIL_CORE_ASYNC_EVENT_INL