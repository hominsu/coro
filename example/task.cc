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

int main() {
  auto t = foo(100);
  try {
    t.get_handle().resume();
    std::printf("%d\n", t.get_handle().promise().result());
  } catch (const std::exception &e) {
    std::printf("%s\n", e.what());
  }

  return 0;
}
