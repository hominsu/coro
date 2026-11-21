#include <gtest/gtest.h>

#include <memory>
#include <utility>
#include <vector>

#include "coro/coro.h"

namespace {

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

TEST(CoroHolderMoveAssignTest, LazyLinkedListVisitsEveryNode) {
  auto walk = []() -> coro::task<> {
    coro::task<node> cur = make(0);
    std::vector<int> values;
    for (;;) {
      node& n = co_await cur;
      values.push_back(n.value);
      if (!n.next.get_handle()) {
        break;
      }
      cur = std::move(n.next);
    }
    EXPECT_EQ(values, (std::vector<int>{0, 1, 2, 3}));
  };

  coro::sync_wait(walk());
}

TEST(CoroHolderMoveAssignTest, SelfMoveAssignThenAwaitYieldsValue) {
  auto make_value = []() -> coro::task<int> { co_return 42; };

  coro::sync_wait([&]() -> coro::task<> {
    coro::task<int> t = make_value();
    const auto handle = t.get_handle();
    coro::task<int>& ref = t;
    t = std::move(ref);
    EXPECT_EQ(t.get_handle(), handle);
    EXPECT_EQ(co_await t, 42);
  }());
}

TEST(CoroHolderMoveAssignTest, OverwriteOwningTaskDestroysPreviousFrame) {
  auto make_value = [](std::shared_ptr<int> value) -> coro::task<int> {
    co_return *value;
  };
  auto first = std::make_shared<int>(1);
  auto second = std::make_shared<int>(2);
  std::weak_ptr<int> first_lifetime = first;
  std::weak_ptr<int> second_lifetime = second;

  coro::sync_wait([&]() -> coro::task<> {
    coro::task<int> cur = make_value(std::move(first));
    const auto previous = cur.get_handle();
    EXPECT_TRUE(previous);
    EXPECT_FALSE(first_lifetime.expired());

    coro::task<int> incoming = make_value(std::move(second));
    const auto replacement = incoming.get_handle();
    cur = std::move(incoming);

    EXPECT_FALSE(incoming.get_handle());
    EXPECT_EQ(cur.get_handle(), replacement);
    EXPECT_NE(cur.get_handle(), previous);
    EXPECT_TRUE(first_lifetime.expired());
    EXPECT_FALSE(second_lifetime.expired());
    EXPECT_EQ(co_await cur, 2);
  }());
}

}  // namespace
