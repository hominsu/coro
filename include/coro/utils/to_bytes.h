#ifndef CORO_UTILS_TO_BYTES_H
#define CORO_UTILS_TO_BYTES_H

#include <array>
#include <concepts>
#include <cstdint>
#include <utility>

namespace coro::utils {

template <std::unsigned_integral T, std::size_t... I>
constexpr auto to_bytes_impl(T val, std::index_sequence<I...>) {
  return std::array<std::uint8_t, sizeof(T)>{
      static_cast<std::uint8_t>(val >> (sizeof(T) - 1 - I) * 8)...};
}

template <std::unsigned_integral T>
constexpr auto to_bytes(T val) {
  return to_bytes_impl(val, std::make_index_sequence<sizeof(T)>{});
}

}  // namespace coro::utils

#endif
