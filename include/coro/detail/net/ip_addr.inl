#ifndef CORO_DETAIL_NET_INL
#define CORO_DETAIL_NET_INL

#include <format>
#include <string>

#include "coro/defs.h"

namespace coro::_ip {

template <std::size_t... I>
CORO_FUNC constexpr ip::v4::v4(std::uint32_t val,
                               std::index_sequence<I...>) noexcept
    : octets{static_cast<std::uint8_t>(val >> ((3 - I) * 8))...} {}

CORO_FUNC constexpr ip::v4::v4(std::uint32_t val) noexcept
    : v4(val, std::make_index_sequence<4>{}) {}

CORO_FUNC constexpr ip::v4::v4(std::uint8_t a, std::uint8_t b, std::uint8_t c,
                               std::uint8_t d) noexcept
    : octets{a, b, c, d} {}

CORO_FUNC constexpr bool ip::v4::is_unspecified() const noexcept {
  return this->bytes[0] == 0 && this->bytes[1] == 0 && this->bytes[2] == 0 &&
         this->bytes[3] == 0;
}

CORO_FUNC constexpr bool ip::v4::is_loopback() const noexcept {
  return this->bytes[0] == 127;
}

// https://datatracker.ietf.org/doc/html/rfc1918#section-3
CORO_FUNC constexpr bool ip::v4::is_private() const noexcept {
  auto &a = this->bytes[0], &b = this->bytes[1];
  return a == 10                              // 10.0.0.0/8
         || (a == 172 && (b & 0xF0) == 0x10)  // 172.16.0.0/12
         || (a == 192 && b == 168);           // 192.168.0.0/16
}

CORO_FUNC constexpr ip::v6 ip::v4::to_ipv6_mapped() const noexcept {
  return v6{0,
            0,
            0,
            0,
            0,
            0,
            0,
            0,
            0,
            0,
            0xFF,
            0xFF,
            this->bytes[0],
            this->bytes[1],
            this->bytes[2],
            this->bytes[3]};
}

CORO_INLINE constexpr std::string ip::v4::to_string() const {
  return std::format("{}", *this);
}

template <std::size_t... I>
CORO_FUNC constexpr ip::v6::v6(const std::uint64_t (&words)[2],
                               std::index_sequence<I...>) noexcept
    : octets{
          static_cast<std::uint8_t>(words[I / 8] >> ((7 - (I % 8)) * 8))...} {}

template <std::size_t... I>
CORO_FUNC constexpr ip::v6::v6(const std::uint16_t (&words)[8],
                               std::index_sequence<I...>) noexcept
    : octets{
          static_cast<std::uint8_t>(words[I / 2] >> ((1 - (I % 2)) * 8))...} {}

CORO_FUNC constexpr ip::v6::v6(std::uint64_t high, std::uint64_t low) noexcept
    : v6({high, low}, std::make_index_sequence<16>{}) {}

CORO_FUNC constexpr ip::v6::v6(std::uint16_t a, std::uint16_t b,
                               std::uint16_t c, std::uint16_t d,
                               std::uint16_t e, std::uint16_t f,
                               std::uint16_t g, std::uint16_t h) noexcept
    : v6({a, b, c, d, e, f, g, h}, std::make_index_sequence<16>{}) {}

}  // namespace coro::_ip

#endif  // CORO_DETAIL_NET_INL
