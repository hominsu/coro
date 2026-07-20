#ifndef CORO_NET_H
#define CORO_NET_H

#include <concepts>
#include <cstdint>
#include <format>
#include <string>
#include <type_traits>
#include <utility>

namespace coro {

namespace _ip {

template <std::size_t N>
struct octets {
  using value_type = std::uint8_t[N];
  value_type bytes;

  constexpr octets() noexcept : bytes{} {};

  template <typename... Args>
    requires(sizeof...(Args) == N &&
             (std::integral<std::remove_cvref_t<Args>> && ...))
  explicit constexpr octets(Args&&... args) noexcept
      : bytes{static_cast<std::uint8_t>(std::forward<Args>(args))...} {};
};

struct ip {
  class v4;
  class v6;
};

class alignas(std::uint32_t) ip::v4 : octets<4> {
  friend struct std::formatter<v4>;

  using octets<4>::octets;

 public:
  explicit constexpr v4(std::uint32_t val) noexcept
      : v4(val, std::make_index_sequence<4>{}) {}

  constexpr bool is_unspecified() const noexcept;
  constexpr bool is_loopback() const noexcept;
  constexpr bool is_private() const noexcept;

  constexpr v6 to_ipv6_mapped() const noexcept;
  constexpr std::string to_string() const noexcept;

  static constexpr v4 unspecified() noexcept { return v4{}; }
  static constexpr v4 localhost() noexcept { return v4{127, 0, 0, 1}; }

 private:
  template <std::size_t... I>
  constexpr v4(std::uint32_t val, std::index_sequence<I...>) noexcept
      : octets{static_cast<std::uint8_t>(val >> ((3 - I) * 8))...} {};
};

class alignas(std::uint64_t) ip::v6 : octets<16> {
  using octets<16>::octets;

 public:
  explicit constexpr v6(std::uint64_t high, std::uint64_t low) noexcept
      : v6(high, low, std::make_index_sequence<16>{}) {}

 private:
  template <std::size_t... I>
  constexpr v6(std::uint64_t high, std::uint64_t low,
               std::index_sequence<I...>) noexcept
      : octets{static_cast<std::uint8_t>((I < 8 ? high : low) >>
                                         ((7 - (I % 8)) * 8))...} {}
};

}  // namespace _ip

using ip_addr = _ip::ip;
using ip_addr4 = _ip::ip::v4;
using ip_addr6 = _ip::ip::v6;

}  // namespace coro

template <>
struct std::formatter<coro::ip_addr4> {
  constexpr auto parse(std::format_parse_context& ctx) {
    auto it = ctx.begin();

    if (it != ctx.end() && *it != '}') {
      throw std::format_error{"invalid format specifier for ip::v4"};
    }

    return it;
  }

  constexpr auto format(const coro::ip_addr4& ip,
                        std::format_context& ctx) const {
    auto& bytes = ip.bytes;

    return std::format_to(
        ctx.out(), "{}.{}.{}.{}", static_cast<unsigned>(ip.bytes[0]),
        static_cast<unsigned>(ip.bytes[1]), static_cast<unsigned>(ip.bytes[2]),
        static_cast<unsigned>(ip.bytes[3]));
  }
};

#include "coro/detail/net/ip_addr.inl"

#endif  // CORO_NET_H
