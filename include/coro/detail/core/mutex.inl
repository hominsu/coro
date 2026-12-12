#ifndef CORO_DETAIL_CORE_MUTEX_INL
#define CORO_DETAIL_CORE_MUTEX_INL

#include <atomic>
#include <coroutine>

#include "coro/defs.h"

namespace coro {

namespace _mutex {

constexpr std::uintptr_t locked_no_waiters = 0, not_locked = 1;

}  // namespace _mutex

class mutex::awaiter_base {
  friend mutex;

 public:
  explicit awaiter_base(mutex& mux) noexcept : mux_(mux), next_(nullptr) {}

  [[nodiscard]] bool await_ready() const noexcept { return false; }
  bool await_suspend(std::coroutine_handle<> h) noexcept;

 private:
  mutex& mux_;
  awaiter_base* next_;
  std::coroutine_handle<> coro_;
};

CORO_FUNC bool mutex::awaiter_base::await_suspend(
    std::coroutine_handle<> h) noexcept {
  coro_ = h;

  std::uintptr_t old_state = mux_.state_.load(std::memory_order_relaxed);

  for (;;) {
    if (old_state == _mutex::not_locked) {
      if (mux_.state_.compare_exchange_weak(
              old_state, _mutex::locked_no_waiters, std::memory_order_acquire,
              std::memory_order_relaxed)) {
        return false;
      }
      continue;
    }

    next_ = reinterpret_cast<awaiter_base*>(old_state);
    if (mux_.state_.compare_exchange_weak(
            old_state, reinterpret_cast<std::uintptr_t>(this),
            std::memory_order_release, std::memory_order_relaxed)) {
      return true;
    }
  }
}

CORO_FUNC mutex::mutex() noexcept
    : state_{_mutex::not_locked}, waiters_{nullptr} {}

CORO_INLINE mutex::~mutex() {
  [[maybe_unused]] const std::uintptr_t state =
      state_.load(std::memory_order_relaxed);
  CORO_ASSERT(state == _mutex::not_locked);
  CORO_ASSERT(waiters_ == nullptr);
}

CORO_FUNC bool mutex::try_lock() noexcept {
  std::uintptr_t old_state = _mutex::not_locked;
  return state_.compare_exchange_strong(old_state, _mutex::locked_no_waiters,
                                        std::memory_order_acquire,
                                        std::memory_order_relaxed);
}

CORO_FUNC auto mutex::lock() noexcept CORO_LIFETIMEBOUND {
  struct awaiter : awaiter_base {
    using awaiter_base::awaiter_base;

    constexpr void await_resume() const noexcept {}
  };

  return awaiter{*this};
}

CORO_FUNC auto mutex::scoped_lock() noexcept CORO_LIFETIMEBOUND {
  struct awaiter : awaiter_base {
    using awaiter_base::awaiter_base;

    [[nodiscard]] lock_guard await_resume() const noexcept {
      return lock_guard{mux_, std::adopt_lock};
    }
  };

  return awaiter{*this};
}

CORO_FUNC void mutex::unlock() noexcept {
  CORO_ASSERT(state_.load(std::memory_order_relaxed) != _mutex::not_locked);

  awaiter_base* head = waiters_;
  if (head == nullptr) {
    std::uintptr_t old_state = _mutex::locked_no_waiters;
    if (state_.compare_exchange_strong(old_state, _mutex::not_locked,
                                       std::memory_order_release,
                                       std::memory_order_relaxed)) {
      return;
    }

    old_state =
        state_.exchange(_mutex::locked_no_waiters, std::memory_order_acquire);

    CORO_ASSERT(old_state != _mutex::locked_no_waiters &&
                old_state != _mutex::not_locked);

    auto* next = reinterpret_cast<awaiter_base*>(old_state);
    do {
      auto* tmp = next->next_;
      next->next_ = head;
      head = next;
      next = tmp;
    } while (next != nullptr);
  }

  CORO_ASSERT(head != nullptr);

  waiters_ = head->next_;

  struct pending_handoffs {
    awaiter_base* first = nullptr;
    awaiter_base* last = nullptr;
    bool draining = false;
  };
  static thread_local pending_handoffs pending;

  if (pending.draining) {
    // The waiter is detached from the mutex queue; reuse its link.
    head->next_ = nullptr;
    if (pending.last != nullptr) {
      pending.last->next_ = head;
    } else {
      pending.first = head;
    }
    pending.last = head;
    return;
  }

  pending.draining = true;
  auto h = head->coro_;
  for (;;) {
    // Resuming can destroy the awaiter or the mutex.
    // Do not access either after this call.
    h.resume();

    auto* next = pending.first;
    if (next == nullptr) {
      break;
    }
    pending.first = next->next_;
    if (pending.first == nullptr) {
      pending.last = nullptr;
    }
    h = next->coro_;
  }
  pending.draining = false;
}

}  // namespace coro

#endif  // CORO_DETAIL_CORE_MUTEX_INL
