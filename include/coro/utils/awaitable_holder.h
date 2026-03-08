#ifndef CORO_UTILS_AWAITABLE_HOLDER_H
#define CORO_UTILS_AWAITABLE_HOLDER_H

#include <type_traits>
#include <utility>

#include "slot.h"

namespace coro::utils {

template <typename T>
class awaitable_holder {
  using awaitable_type = T;

 public:
  template <typename Awaitable>
    requires std::constructible_from<awaitable_type, Awaitable&&>
  explicit awaitable_holder(Awaitable&& awaitable) noexcept(
      std::is_nothrow_constructible_v<awaitable_type, Awaitable&&>) {
    value_.construct(std::forward<Awaitable>(awaitable));
    has_value_ = true;
  }

  ~awaitable_holder() {
    if (has_value_) {
      value_.destruct();
    }
  }

  awaitable_holder(const awaitable_holder&) = delete;
  awaitable_holder& operator=(const awaitable_holder&) = delete;

  awaitable_holder(awaitable_holder&& rhs) noexcept
      : value_(std::exchange(rhs.value_, {})),
        has_value_(std::exchange(rhs.has_value_, false)) {}
  awaitable_holder& operator=(awaitable_holder&& rhs) noexcept {
    if (this != std::addressof(rhs)) {
      if (has_value_) {
        value_.destruct();
      }
      value_ = std::exchange(rhs.value_, {});
      has_value_ = std::exchange(rhs.has_value_, false);
    }
    return *this;
  }

 protected:
  slot<awaitable_type> value_;
  bool has_value_;
};

}  // namespace coro::utils

#endif  // CORO_UTILS_AWAITABLE_HOLDER_H
