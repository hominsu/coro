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

 private:
  template <std::size_t... I>
  constexpr v4(std::uint32_t val, std::index_sequence<I...>) noexcept;

 public:
  explicit constexpr v4(std::uint32_t val) noexcept;
  explicit constexpr v4(std::uint8_t a, std::uint8_t b, std::uint8_t c,
                        std::uint8_t d) noexcept;

  static constexpr v4 unspecified() noexcept { return v4{}; }
  static constexpr v4 localhost() noexcept { return v4{127, 0, 0, 1}; }

  constexpr bool is_unspecified() const noexcept;
  constexpr bool is_loopback() const noexcept;
  constexpr bool is_private() const noexcept;

  constexpr v6 to_ipv6_mapped() const noexcept;
  constexpr std::string to_string() const;
};

class alignas(std::uint64_t) ip::v6 : octets<16> {
  friend struct std::formatter<v6>;

  using octets<16>::octets;

 private:
  template <std::size_t... I>
  constexpr v6(const std::uint64_t (&words)[2],
               std::index_sequence<I...>) noexcept;

  template <std::size_t... I>
  constexpr v6(const std::uint16_t (&words)[8],
               std::index_sequence<I...>) noexcept;

 public:
  explicit constexpr v6(std::uint64_t high, std::uint64_t low) noexcept;
  explicit constexpr v6(std::uint16_t a, std::uint16_t b, std::uint16_t c,
                        std::uint16_t d, std::uint16_t e, std::uint16_t f,
                        std::uint16_t g, std::uint16_t h) noexcept;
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
