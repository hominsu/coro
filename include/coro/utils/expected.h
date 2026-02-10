#ifndef CORO_UTILS_EXPECTED_H
#define CORO_UTILS_EXPECTED_H

#include <exception>

#include "coro/utils/box.h"

namespace coro::utils {

template <typename T>
struct expected {
  enum class result_type { empty, value, exception };

  result_type result_type_{result_type::empty};
  union {
    box<T> value;
    box<std::exception_ptr> exception_ptr;
  };

  expected() noexcept {}
  ~expected() { reset(); }

  void reset() noexcept {
    switch (std::exchange(result_type_, result_type::empty)) {
      case result_type::value:
        box_destroy(value);
        break;
      case result_type::exception:
        box_destroy(exception_ptr);
        break;
      default:;
    }
  }
};

}  // namespace coro::utils

#endif  // CORO_UTILS_EXPECTED_H
