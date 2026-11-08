#ifndef CORO_UTILS_SCOPED_GUARD_H
#define CORO_UTILS_SCOPED_GUARD_H

#include <type_traits>
#include <utility>

#include "coro/defs.h"

namespace coro::utils {

template <typename Func>
struct [[nodiscard]] scope_guard {
 private:
  static_assert(std::is_nothrow_move_constructible_v<Func>);
  static_assert(std::is_nothrow_invocable_v<Func>);

  CORO_NO_UNIQUE_ADDRESS Func func_;
  bool released_{false};

 public:
  explicit scope_guard(Func&& func) noexcept
      : func_(std::forward<Func>(func)) {}
  ~scope_guard() { reset(); }

  scope_guard(const scope_guard&) = delete;
  scope_guard& operator=(const scope_guard&) = delete;

  scope_guard(scope_guard&&) = delete;
  scope_guard& operator=(scope_guard&&) = delete;

  void release() noexcept { released_ = true; }

  void reset() noexcept {
    if (!std::exchange(released_, true)) {
      std::forward<Func>(func_)();
    }
  }
};

template <typename Func>
scope_guard(Func&& func) -> scope_guard<Func>;

}  // namespace coro::utils

#endif  // CORO_UTILS_SCOPED_GUARD_H
