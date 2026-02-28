#ifndef CORO_UTILS_CELL_H
#define CORO_UTILS_CELL_H

#include <cstddef>
#include <new>

namespace coro::utils {

template <typename T>
class cell {
 public:
  T* raw_ptr() noexcept { return reinterpret_cast<T*>(storage_); }
  T const* raw_ptr() const noexcept {
    return reinterpret_cast<T const*>(storage_);
  }

  T* ptr() noexcept { return std::launder(reinterpret_cast<T*>(storage_)); }
  T const* ptr() const noexcept {
    return std::launder(reinterpret_cast<T const*>(storage_));
  }

 private:
  alignas(alignof(T)) std::byte storage_[sizeof(T)]{};
};

}  // namespace coro::utils

#endif  // CORO_UTILS_CELL_H
