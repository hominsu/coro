#ifndef CORO_UTILS_RETURN_VALUE_OR_VOID_H
#define CORO_UTILS_RETURN_VALUE_OR_VOID_H

#include <concepts>
#include <type_traits>

#include "coro/defs.h"
#include "coro/type_traits.h"
#include "coro/utils/coro_result.h"

namespace coro::utils {

namespace _return_value_or_void {

template <typename T, bool nothrow, bool aligned>
struct return_void {
  struct type : result<T, nothrow, aligned>::type {
    void return_void() noexcept { CORO_ASSERT(false); }
  };
};

template <bool nothrow, bool aligned>
struct return_void<void, nothrow, aligned> {
  struct type : result<void, nothrow, aligned>::type {
    void return_void() noexcept { this->set_value(); }
  };
};

template <typename T, bool nothrow, bool aligned>
struct return_value_or_void {
  struct type : result<T, nothrow, aligned>::type {
    template <
        typename Value = std::conditional_t<std::is_reference_v<T>, void, T>>
      requires std::convertible_to<Value, T> &&
               std::constructible_from<T, Value> &&
               (!coro::reference_converts_from_temporary_v<T, Value>)
    void return_value(Value&& value) noexcept(
        std::is_nothrow_constructible_v<T, Value>) {
      this->set_value(std::forward<Value>(value));
    }
  };
};

template <bool nothrow, bool aligned>
struct return_value_or_void<void, nothrow, aligned> {
  struct type : result<void, nothrow, aligned>::type {
    void return_void() noexcept { this->set_value(); }
  };
};

}  // namespace _return_value_or_void

template <typename T, bool nothrow, bool aligned = false>
using return_void =
    _return_value_or_void::return_void<T, nothrow, aligned>::type;

template <typename T, bool nothrow, bool aligned = false>
using return_value_or_void =
    _return_value_or_void::return_value_or_void<T, nothrow, aligned>::type;

}  // namespace coro::utils

#endif  // CORO_UTILS_RETURN_VALUE_OR_VOID_H
