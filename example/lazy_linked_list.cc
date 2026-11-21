#include <cstdio>
#include <utility>

#include "coro/coro.h"

struct node {
  int value;
  coro::task<node> next;
};

coro::task<node> make(int i) {
  if (i == 3) {
    co_return node{i, {}};
  }
  co_return node{i, make(i + 1)};
}

coro::task<> walk() {
  coro::task<node> cur = make(0);
  for (;;) {
    node& n = co_await cur;
    std::printf("%d\n", n.value);
    if (!n.next.get_handle()) {
      break;
    }
    cur = std::move(n.next);
  }
}

int main() {
  coro::sync_wait(walk());
  return 0;
}
