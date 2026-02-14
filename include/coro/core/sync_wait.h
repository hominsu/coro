#ifndef CORO_CORE_SYNC_WAIT_H
#define CORO_CORE_SYNC_WAIT_H

#include <type_traits>
#include <utility>

#include "coro/core/sync_manual_reset_event.h"
#include "coro/core/sync_wait_task.h"
#include "coro/type_traits.h"

namespace coro {

namespace detail {

template <typename Awaitable>
  requires is_awaitable<Awaitable>
struct sync_wait_result {
  using awaiter_result = awaiter_result_t<Awaitable>;
  using type =
      std::conditional_t<std::is_rvalue_reference_v<Awaitable> &&
                             std::is_rvalue_reference_v<awaiter_result>,
                         std::remove_reference_t<awaiter_result>,
                         awaiter_result>;
};

}  // namespace detail

template <typename Awaitable>
  requires is_awaitable<Awaitable>
using sync_wait_result_t = detail::sync_wait_result<Awaitable>::type;

template <typename Awaitable>
  requires is_awaitable<Awaitable&&>
sync_wait_result_t<Awaitable&&> sync_wait(Awaitable&& awaitable) {
  auto task = coro::make_sync_wait_task(std::forward<Awaitable>(awaitable));
  sync_manual_reset_event event;
  task.start(event);
  event.wait();
  return std::move(task).result();
}

}  // namespace coro

#endif  // CORO_CORE_SYNC_WAIT_H
