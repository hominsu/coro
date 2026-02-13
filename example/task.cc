#include <cstdio>
#include <stdexcept>

#include "coro/core/sync_manual_reset_event.h"
#include "coro/coro.h"

coro::task<int> bar(int i) {
  std::printf("%d\n", i);
  co_return i;
}

coro::task<int> foo(const int count) {
  int sum = 0;
  for (int i = 0; i < count; ++i) {
    sum += co_await bar(i);
  }
  co_return sum;
}

coro::task<int> boom() {
  throw std::runtime_error("boom");
  co_return 0;
}

coro::task<void> reuse_exception_task() {
  auto t = boom();
  for (int i = 0; i < 2; ++i) {
    try {
      co_await t;
    } catch (const std::exception &e) {
      std::printf("caught[%d]: %s\n", i, e.what());
    }
  }
  co_return;
}

int main() {
  {
    auto t = coro::make_sync_wait_task([]() -> coro::task<int> {
      co_return co_await foo(100);
    }());

    coro::sync_manual_reset_event event;
    t.start(event);
    event.wait();
    std::printf("%d\n", t.result());
  }

  {
    auto t = foo(100);
    try {
      t.get_handle().resume();
      std::printf("%d\n", t.get_handle().promise().result());
    } catch (const std::exception &e) {
      std::printf("%s\n", e.what());
    }
  }

  {
    auto t = reuse_exception_task();
    const auto h = t.get_handle();
    while (!h.done()) {
      h.resume();
    }
  }

  return 0;
}
