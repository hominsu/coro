#ifndef CORO_UTILS_PAYLOAD_H
#define CORO_UTILS_PAYLOAD_H

#include <utility>

#include "slot.h"

namespace coro::utils {

template <typename T, bool aligned = false>
struct payload {
  enum class result_type { empty, value };

  result_type type{result_type::empty};
  union {
    slot<T, aligned> value;
  };

  payload() noexcept {}
  ~payload() { reset(); }

  payload(const payload&) = delete;
  payload& operator=(const payload&) = delete;
  payload(payload&&) = delete;
  payload& operator=(payload&&) = delete;

  void reset() noexcept {
    switch (std::exchange(type, result_type::empty)) {
      case result_type::value:
        slot_destroy(value);
        break;
      default:;
    }
  }
};

}  // namespace coro::utils

#endif  // CORO_UTILS_PAYLOAD_H
