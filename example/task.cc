#include <cstdio>
#include <stdexcept>

#include "coro/coro.h"

coro::nothrow_task<int> bar(int i) {
  std::printf("%d\n", i);
  co_return i;
}

coro::nothrow_task<int> foo(const int count) {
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
    } catch (const std::exception& e) {
      std::printf("caught[%d]: %s\n", i, e.what());
    }
  }
  co_return;
}

int main() {
  {
    const auto i = coro::sync_wait(foo(10));
    std::printf("%d\n", i);
  }

  {
    coro::sync_wait(reuse_exception_task());
  }

  return 0;
}
