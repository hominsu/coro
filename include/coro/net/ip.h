#ifndef CORO_NET_H
#define CORO_NET_H

#include <cstdint>
#include <type_traits>
#include <utility>

namespace coro {

class ip_addr4 {
  using value_type = std::uint8_t[4];

 public:
  constexpr ip_addr4() : data{} {}
  explicit constexpr ip_addr4(std::uint32_t val)
      : ip_addr4(val, std::make_index_sequence<4>{}) {}

  constexpr const value_type& bytes() const { return data; }

 private:
  template <std::size_t... I>
  explicit constexpr ip_addr4(std::uint32_t val, std::index_sequence<I...>)
      : data{static_cast<std::uint8_t>(val >> ((3 - I) * 8))...} {}

 private:
  alignas(std::uint32_t) value_type data;
};

class ip_addr6 {
  using value_type = std::uint8_t[16];

 public:
  constexpr ip_addr6() : data{} {}
  explicit constexpr ip_addr6(std::uint64_t high, std::uint64_t low)
      : ip_addr6(high, low, std::make_index_sequence<16>{}) {}

  constexpr const value_type& bytes() const { return data; }

 private:
  template <std::size_t... I>
  explicit constexpr ip_addr6(std::uint64_t high, std::uint64_t low,
                              std::index_sequence<I...>)
      : data{static_cast<std::uint8_t>((I < 8 ? high : low) >>
                                       ((7 - (I % 8)) * 8))...} {}

 private:
  alignas(std::uint64_t) value_type data;
};

}  // namespace coro

#endif
