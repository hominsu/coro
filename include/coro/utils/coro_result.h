#ifndef CORO_UTILS_CORO_RESULT_H
#define CORO_UTILS_CORO_RESULT_H

#include <exception>
#include <type_traits>
#include <utility>

#include "expected.h"
#include "payload.h"

namespace coro::utils {

template <typename T, bool nothrow, bool aligned = false>
struct result {
  struct type {
    using value_type =
        std::conditional_t<nothrow, payload<T, aligned>, expected<T, aligned>>;

    value_type res;

    void unhandled_exception() noexcept {
      if constexpr (nothrow) {
        std::terminate();
      } else {
        res.emplace_exception(std::current_exception());
      }
    }

    decltype(auto) result() & noexcept(nothrow) { return res.get(); }
    decltype(auto) result() && noexcept(nothrow) {
      return std::move(res).get();
    }

    template <typename... Args>
      requires requires(value_type& storage, Args&&... args) {
        storage.emplace(std::forward<Args>(args)...);
      }
    void set_value(Args&&... args) noexcept(
        nothrow || noexcept(res.emplace(std::forward<Args>(args)...))) {
      res.emplace(std::forward<Args>(args)...);
    }
  };
};

}  // namespace coro::utils

#endif  // CORO_UTILS_CORO_RESULT_H
