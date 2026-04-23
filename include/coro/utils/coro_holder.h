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
      : coro(h) {}

  ~coro_holder() {
    if (coro) {
      coro.destroy();
    }
  }

  coro_holder(const coro_holder &) = delete;
  coro_holder &operator=(const coro_holder &) = delete;

  coro_holder(coro_holder &&rhs) noexcept
      : coro(std::exchange(rhs.coro, nullptr)) {}
  coro_holder &operator=(coro_holder &&rhs) noexcept {
    if (this != std::addressof(rhs)) {
      if (coro) {
        coro.destroy();
      }
      coro = std::exchange(rhs.coro, nullptr);
    }
    return *this;
  }

 protected:
  std::coroutine_handle<promise_type> coro;
};

}  // namespace coro::utils

#endif  // CORO_UTILS_CORO_HOLDER_H
