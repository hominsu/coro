#ifndef CORO_UTILS_CORO_HOLDER_H
#define CORO_UTILS_CORO_HOLDER_H

#include <coroutine>
#include <utility>

namespace coro::utils {

template <typename Promise>
class coro_holder {
 public:
  using promise_type = Promise;

  coro_holder() noexcept = default;
  explicit coro_holder(std::coroutine_handle<promise_type> h) noexcept
      : coro_(h) {}

  ~coro_holder() {
    if (coro_) {
      coro_.destroy();
    }
  }

  coro_holder(const coro_holder&) = delete;
  coro_holder& operator=(const coro_holder&) = delete;

  coro_holder(coro_holder&& rhs) noexcept
      : coro_(std::exchange(rhs.coro_, nullptr)) {}
  coro_holder& operator=(coro_holder&& rhs) noexcept {
    coro_holder incoming(std::move(rhs));
    std::swap(coro_, incoming.coro_);
    return *this;
  }

 protected:
  std::coroutine_handle<promise_type> coro_;
};

}  // namespace coro::utils

#endif  // CORO_UTILS_CORO_HOLDER_H
