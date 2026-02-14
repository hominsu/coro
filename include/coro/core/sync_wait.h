#ifndef CORO_CORE_SYNC_WAIT_H
#define CORO_CORE_SYNC_WAIT_H

#include <type_traits>
#include <utility>

#include "coro/core/sync_manual_reset_event.h"
#include "coro/core/sync_wait_task.h"
#include "coro/type_traits.h"

namespace coro {

template <typename Awaitable>
  requires is_awaitable<Awaitable&&>
awaiter_result_t<Awaitable&&> sync_wait(Awaitable&& awaitable) {
  auto task = coro::make_sync_wait_task(std::forward<Awaitable>(awaitable));
  sync_manual_reset_event event;
  task.start(event);
  event.wait();
  return std::move(task).result();
}

}  // namespace coro

#endif  // CORO_CORE_SYNC_WAIT_H
