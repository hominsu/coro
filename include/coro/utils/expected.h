#ifndef CORO_UTILS_EXPECTED_H
#define CORO_UTILS_EXPECTED_H

#include <exception>
#include <type_traits>
#include <utility>

#include "coro/defs.h"
#include "slot.h"

namespace coro::utils {

template <typename T, bool aligned = false>
class expected {
  using slot_type = slot<T, aligned>;
  enum class state : unsigned char { empty, value, exception };

 public:
  expected() noexcept {}
  ~expected() { reset(); }

  expected(const expected&) = delete;
  expected& operator=(const expected&) = delete;

  [[nodiscard]] bool has_value() const noexcept {
    return state_ == state::value;
  }

  template <typename... Args>
    requires requires(slot_type& s, Args&&... args) {
      slot_emplace(s, std::forward<Args>(args)...);
    }
  void emplace(Args&&... args) noexcept(
      noexcept(slot_emplace(value_, std::forward<Args>(args)...))) {
    reset();
    slot_emplace(value_, std::forward<Args>(args)...);
    state_ = state::value;
  }

  void emplace_exception(std::exception_ptr error) noexcept {
    CORO_ASSERT(error);
    reset();
    slot_emplace(exception_, std::move(error));
    state_ = state::exception;
  }

  decltype(auto) get(this auto&& self) {
    if (self.state_ == state::exception) {
      std::rethrow_exception(self.exception_.get());
    }
    CORO_ASSERT(self.has_value());
    if constexpr (!std::is_void_v<T>) {
      return std::forward_like<decltype(self)>(self.value_).get();
    }
  }

  void reset() noexcept {
    switch (std::exchange(state_, state::empty)) {
      case state::value:
        slot_destroy(value_);
        break;
      case state::exception:
        slot_destroy(exception_);
        break;
      case state::empty:
        break;
    }
  }

 private:
  state state_ = state::empty;
  union {
    slot_type value_;
    slot<std::exception_ptr, aligned> exception_;
  };
};

}  // namespace coro::utils

#endif  // CORO_UTILS_EXPECTED_H
