#ifndef CORO_UTILS_PAYLOAD_H
#define CORO_UTILS_PAYLOAD_H

#include <utility>

#include "coro/utils/slot.h"

namespace coro::utils {

template <typename T>
struct payload {
  enum class result_type { empty, value };

  result_type type{result_type::empty};
  union {
    slot<T> value;
  };

  payload() noexcept {}
  ~payload() { reset(); }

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
