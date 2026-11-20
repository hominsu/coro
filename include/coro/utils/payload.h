#ifndef CORO_UTILS_PAYLOAD_H
#define CORO_UTILS_PAYLOAD_H

#include <type_traits>
#include <utility>

#include "coro/defs.h"
#include "slot.h"

namespace coro::utils {

template <typename T, bool aligned = false>
class payload {
  using slot_type = slot<T, aligned>;

 public:
  payload() noexcept = default;
  ~payload() { reset(); }

  payload(const payload&) = delete;
  payload& operator=(const payload&) = delete;

  [[nodiscard]] bool has_value() const noexcept { return engaged_; }

  template <typename... Args>
    requires requires(slot_type& s, Args&&... args) {
      s.construct(std::forward<Args>(args)...);
    }
  void emplace(Args&&... args) noexcept(
      noexcept(value_.construct(std::forward<Args>(args)...))) {
    reset();
    value_.construct(std::forward<Args>(args)...);
    engaged_ = true;
  }

  decltype(auto) get(this auto&& self) noexcept {
    CORO_ASSERT(self.has_value());
    if constexpr (!std::is_void_v<T>) {
      return std::forward_like<decltype(self)>(self.value_).get();
    }
  }

  void reset() noexcept {
    if (std::exchange(engaged_, false)) {
      value_.destruct();
    }
  }

 private:
  slot_type value_;
  bool engaged_ = false;
};

}  // namespace coro::utils

#endif  // CORO_UTILS_PAYLOAD_H
