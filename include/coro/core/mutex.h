#ifndef CORO_CORE_MUTEX_H
#define CORO_CORE_MUTEX_H

#include <atomic>
#include <mutex>

namespace coro {

class mutex {
  class awaiter_base;

 public:
  mutex() noexcept;
  ~mutex();

  bool try_lock() noexcept;
  auto lock() noexcept;
  auto scoped_lock() noexcept;
  void unlock() noexcept;

 private:
  std::atomic<std::uintptr_t> state_;
  awaiter_base* waiters_;
};

class lock_guard {
 public:
  explicit lock_guard(mutex& mu, std::adopt_lock_t) noexcept : mu_(&mu) {}
  ~lock_guard() {
    if (mu_ != nullptr) [[likely]] {
      mu_->unlock();
    }
  }

  lock_guard(const lock_guard&) = delete;
  lock_guard& operator=(const lock_guard&) = delete;

 private:
  mutex* mu_;
};

}  // namespace coro

#include "coro/detail/core/mutex.inl"

#endif  // CORO_CORE_MUTEX_H
