#ifndef CORO_CORE_ASYNC_EVENT_H
#define CORO_CORE_ASYNC_EVENT_H

#include <atomic>

#include "coro/defs.h"

namespace coro {

class async_manual_reset_event {
  class awaiter;
  friend class awaiter;

 public:
  explicit async_manual_reset_event(const bool initially_set = false) noexcept
      : state_(initially_set ? this : nullptr) {}

  async_manual_reset_event(const async_manual_reset_event&) = delete;
  async_manual_reset_event(async_manual_reset_event&&) = delete;
  async_manual_reset_event& operator=(const async_manual_reset_event&) = delete;
  async_manual_reset_event& operator=(async_manual_reset_event&&) = delete;

  bool is_set() const noexcept;

  awaiter operator co_await() const noexcept CORO_LIFETIMEBOUND;

  void set() noexcept;
  void reset() noexcept;

 private:
  mutable std::atomic<void*> state_;
};

}  // namespace coro

#include "coro/detail/core/async_event.inl"

#endif  // CORO_CORE_ASYNC_EVENT_H
