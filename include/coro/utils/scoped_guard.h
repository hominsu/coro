#ifndef CORO_UTILS_SCOPED_GUARD_H
#define CORO_UTILS_SCOPED_GUARD_H

#include <memory>
#include <type_traits>

namespace coro {

template <typename Func>
struct [[nodiscard]] scope_guard {
  explicit scope_guard(Func&& func) noexcept : func_(std::move(func)) {}
  ~scope_guard() { reset(); }

  void release() noexcept { released_ = true; }

  void reset() noexcept {
    if (!std::exchange(released_, true)) {
      std::move(func_)();
    }
  }

 private:
  static_assert(std::is_nothrow_move_constructible_v<Func>);
  static_assert(std::is_nothrow_invocable_v<Func>);
  [[no_unique_address]] Func func_;
  bool released_{false};
};

template <typename Func>
scope_guard(Func&& func) -> scope_guard<Func>;

}  // namespace coro

#endif  // CORO_UTILS_SCOPED_GUARD_H
