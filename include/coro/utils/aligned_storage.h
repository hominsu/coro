#ifndef CORO_UTILS_ALIGNED_STORAGE_H
#define CORO_UTILS_ALIGNED_STORAGE_H

#include <algorithm>
#include <bit>
#include <cstddef>

namespace coro::utils {

namespace _aligned_storage {

constexpr std::size_t default_align(const std::size_t len) {
  return std::bit_floor(std::min(len, alignof(std::max_align_t)));
}

template <std::size_t len, std::size_t align>
struct aligned_storage {
  alignas(align) std::byte data[len];
};

}  // namespace _aligned_storage

template <std::size_t len,
          std::size_t align = _aligned_storage::default_align(len)>
using aligned_storage_t = _aligned_storage::aligned_storage<len, align>;

template <typename T>
using aligned_storage_for_t =
    _aligned_storage::aligned_storage<sizeof(T), alignof(T)>;

}  // namespace coro::utils

#endif  // CORO_UTILS_ALIGNED_STORAGE_H
