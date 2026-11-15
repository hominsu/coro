#ifndef CORO_UTILS_EXPECTED_H
#define CORO_UTILS_EXPECTED_H

#include <exception>
#include <utility>

#include "slot.h"

namespace coro::utils {

template <typename T, bool aligned = false>
struct expected {
  enum class result_type { empty, value, exception };

  result_type type{result_type::empty};
  union {
    slot<T, aligned> value;
    slot<std::exception_ptr, aligned> exception_ptr;
  };

  expected() noexcept {}
  ~expected() { reset(); }

  expected(const expected&) = delete;
  expected& operator=(const expected&) = delete;
  expected(expected&&) = delete;
  expected& operator=(expected&&) = delete;

  void reset() noexcept {
    switch (std::exchange(type, result_type::empty)) {
      case result_type::value:
        slot_destroy(value);
        break;
      case result_type::exception:
        slot_destroy(exception_ptr);
        break;
      default:;
    }
  }
};

}  // namespace coro::utils

#endif  // CORO_UTILS_EXPECTED_H
