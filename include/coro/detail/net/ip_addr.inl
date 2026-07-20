#ifndef CORO_DETAIL_NET_INL
#define CORO_DETAIL_NET_INL

#include <format>
#include <string>

#include "coro/defs.h"

namespace coro::_ip {

CORO_FUNC constexpr bool ip::v4::is_unspecified() const noexcept {
  return this->bytes[0] == 0;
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

CORO_FUNC constexpr std::string ip::v4::to_string() const {
  return std::format("{}", *this);
}

}  // namespace coro::_ip

#endif  // CORO_DETAIL_NET_INL
