#ifndef CORO_UTILS_CORO_RESULT_H
#define CORO_UTILS_CORO_RESULT_H

#include <type_traits>

#include "coro/defs.h"
#include "expected.h"
#include "payload.h"

namespace coro::utils {

template <typename T, bool nothrow, bool aligned = false>
struct result {
  struct type {
    using value_type =
        std::conditional_t<nothrow, payload<T, aligned>, expected<T, aligned>>;
    using result_type = value_type::result_type;

    value_type res;

    void unhandled_exception() noexcept {
      if constexpr (nothrow) {
        std::terminate();
      } else {
        res.reset();
        utils::slot_emplace(res.exception_ptr, std::current_exception());
        res.type = result_type::exception;
      }
    }

    decltype(auto) result() & noexcept(nothrow) {
      if constexpr (!nothrow) {
        if (res.type == result_type::exception) {
          std::rethrow_exception(res.exception_ptr.get());
        }
      }

      CORO_ASSERT(res.type == result_type::value);
      return res.value.get();
    }

    decltype(auto) result() && noexcept(nothrow) {
      if constexpr (!nothrow) {
        if (res.type == result_type::exception) {
          std::rethrow_exception(res.exception_ptr.get());
        }
      }

      CORO_ASSERT(res.type == result_type::value);
      return std::move(res.value).get();
    }

    template <typename... Args>
    void set_value(Args&&... args) noexcept(
        nothrow || std::is_nothrow_constructible_v<T, Args...>) {
      res.reset();
      utils::slot_emplace(res.value, std::forward<Args>(args)...);
      res.type = result_type::value;
    }
  };
};

}  // namespace coro::utils

#endif  // CORO_UTILS_CORO_RESULT_H
