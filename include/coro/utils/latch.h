#ifndef CORO_UTILS_LATCH_H
#define CORO_UTILS_LATCH_H

#include <atomic>
#include <coroutine>
#include <cstddef>

namespace coro::utils {

class latch {
 public:
  explicit latch(const std::size_t count) noexcept
      : count_(count), awaiting_coroutine_(nullptr) {}

  bool is_ready() const noexcept {
    return count_.load(std::memory_order_acquire) == 0;
  }

  void set_awaiting_coroutine(
      const std::coroutine_handle<> awaiting_coroutine) noexcept {
    awaiting_coroutine_ = awaiting_coroutine;
  }

  [[nodiscard]] std::coroutine_handle<> count_down() noexcept {
    if (count_.fetch_sub(1, std::memory_order_acq_rel) == 1) {
      return awaiting_coroutine_;
    }
    return std::noop_coroutine();
  }

 private:
  std::atomic<std::size_t> count_;
  std::coroutine_handle<> awaiting_coroutine_;
};

}  // namespace coro::utils

#endif  // CORO_UTILS_LATCH_H
