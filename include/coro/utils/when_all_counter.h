#ifndef CORO_UTILS_WHEN_ALL_COUNTER_H
#define CORO_UTILS_WHEN_ALL_COUNTER_H

#include <atomic>
#include <coroutine>
#include <cstdint>

namespace coro::utils {

class when_all_counter {
 public:
  explicit when_all_counter(const std::size_t count) noexcept
      : count_(count + 1), awaiting_coroutine_(nullptr) {}

 private:
  std::atomic<std::size_t> count_;
  std::coroutine_handle<> awaiting_coroutine_;
};

}  // namespace coro::utils

#endif  // CORO_UTILS_WHEN_ALL_COUNTER_H
