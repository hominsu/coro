#ifndef CORO_CORE_SYNC_MANUAL_RESET_EVENT_H
#define CORO_CORE_SYNC_MANUAL_RESET_EVENT_H

#include <condition_variable>
#include <mutex>

namespace coro {

class sync_manual_reset_event {
 public:
  explicit sync_manual_reset_event(const bool initially_set = false) noexcept
      : state_(initially_set) {}

  void set() noexcept {
    std::lock_guard guard(mux_);
    state_ = true;
    cv_.notify_all();
  }

  void reset() noexcept {
    std::lock_guard guard(mux_);
    state_ = false;
  }

  void wait() noexcept {
    std::unique_lock lock(mux_);
    cv_.wait(lock, [this] { return state_; });
  }

 private:
  bool state_;
  std::mutex mux_;
  std::condition_variable cv_;
};

}  // namespace coro

#endif  // CORO_CORE_SYNC_MANUAL_RESET_EVENT_H
