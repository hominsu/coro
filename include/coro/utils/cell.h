#ifndef CORO_UTILS_CELL_H
#define CORO_UTILS_CELL_H

#include <cstddef>
#include <new>
#include <type_traits>

namespace coro::utils {

template <typename T>
struct cell {
  static_assert(std::is_trivially_copyable_v<T> &&
                "cell<T> requires T to be trivially copyable");

  union {
    alignas(alignof(T)) std::byte storage[sizeof(T)];
  };

  T* raw_ptr() noexcept { return reinterpret_cast<T*>(storage); }
  T const* raw_ptr() const noexcept {
    return reinterpret_cast<T const*>(storage);
  }

  T* ptr() noexcept { return std::launder(reinterpret_cast<T*>(storage)); }
  T const* ptr() const noexcept {
    return std::launder(reinterpret_cast<T const*>(storage));
  }
};

}  // namespace coro::utils

#endif  // CORO_UTILS_CELL_H
