#ifndef CORO_TYPE_TRAITS_H
#define CORO_TYPE_TRAITS_H

#include <type_traits>

#include "coro/utils/get_awaiter.h"

namespace coro {

template <typename T>
concept awaitable = requires(T&& t) {
  { utils::get_awaiter(std::forward<T>(t)) };
};

template <awaitable Awaitable>
using awaiter_t = decltype(utils::get_awaiter(std::declval<Awaitable>()));

template <awaitable Awaitable>
using awaiter_result_t =
    decltype(std::declval<std::add_lvalue_reference_t<awaiter_t<Awaitable>>>()
                 .await_resume());

template <typename T>
using remove_rvalue_reference_t =
    std::conditional_t<std::is_rvalue_reference_v<T>,
                       std::remove_reference_t<T>, T>;

template <typename T>
concept reference = std::is_reference_v<T>;

}  // namespace coro

#endif  // CORO_TYPE_TRAITS_H
