#ifndef CORO_TYPE_TRAITS_H
#define CORO_TYPE_TRAITS_H

#include <type_traits>

#include "coro/utils/get_awaiter.h"

namespace coro {

template <typename T>
concept is_awaitable = requires(T &&t) {
  { utils::get_awaiter(std::forward<T>(t)) };
};

template <typename T>
  requires is_awaitable<T>
using awaiter_t = decltype(utils::get_awaiter(std::declval<T>()));

template <typename T>
  requires is_awaitable<T>
using awaiter_result_t = decltype(std::declval<awaiter_t<T>>().await_resume());

template <typename T>
using remove_rvalue_reference_t =
    std::conditional_t<std::is_rvalue_reference_v<T>,
                       std::remove_reference_t<T>, T>;

}  // namespace coro

#endif  // CORO_TYPE_TRAITS_H
