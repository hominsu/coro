#ifndef CORO_TYPE_INFO_H
#define CORO_TYPE_INFO_H

#include <typeinfo>

#include "defs.h"

#if CORO_HAS_RTTI
#define CORO_TYPE_INFO_OF(...) (&typeid(__VA_ARGS__))
#else
#define CORO_TYPE_INFO_OF(...) \
  ((sizeof(__VA_ARGS__)), static_cast<std::type_info const*>(nullptr))
#endif

namespace coro {

template <typename T>
CORO_ERASE constexpr std::type_info const* type_info_of() {
  return CORO_TYPE_INFO_OF(T);
}

template <typename T>
CORO_ERASE constexpr std::type_info const* type_info_of(
    [[maybe_unused]] T const& t) {
  return CORO_TYPE_INFO_OF(t);
}

}  // namespace coro

#endif  // CORO_TYPE_INFO_H
