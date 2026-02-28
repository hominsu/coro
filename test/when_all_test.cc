#include <gtest/gtest.h>

#include <string>

#include "coro/coro.h"

namespace {

struct TaskFlavor {
  template <typename T = void>
  using task_t = coro::task<T>;
};

struct NothrowTaskFlavor {
  template <typename T = void>
  using task_t = coro::nothrow_task<T>;
};

template <typename Flavor>
class WhenAllContractTest : public testing::Test {};

using WhenAllFlavors = testing::Types<TaskFlavor, NothrowTaskFlavor>;
TYPED_TEST_SUITE(WhenAllContractTest, WhenAllFlavors);

TYPED_TEST(WhenAllContractTest, NoArgs) {
  [[maybe_unused]] std::tuple<> result = coro::sync_wait(coro::when_all());
}

TYPED_TEST(WhenAllContractTest, OneArgs) {
  using void_task = TypeParam::template task_t<>;
  using string_task = TypeParam::template task_t<std::string>;

  bool started = false;
  bool finished = false;

  auto f = [&](coro::async_manual_reset_event& event) -> string_task {
    started = true;
    co_await event;
    finished = true;
    co_return "foo";
  };

  coro::async_manual_reset_event event;

  auto when_all_task = coro::when_all(f(event));
  EXPECT_FALSE(started);

  coro::sync_wait(coro::when_all_ready(
      [&]() -> void_task {
        auto [s] = co_await when_all_task;
        EXPECT_EQ(s, "foo");
      }(),
      [&]() -> void_task {
        EXPECT_TRUE(started);
        EXPECT_FALSE(finished);
        event.set();
        EXPECT_TRUE(finished);
        co_return;
      }()));
}

TYPED_TEST(WhenAllContractTest, WithVoidTask) {
  using void_task = TypeParam::template task_t<>;
  using int_task = TypeParam::template task_t<int>;

  int void_task_count = 0;
  auto make_void_task = [&]() -> void_task {
    ++void_task_count;
    co_return;
  };

  auto make_int_task = [](int x) -> int_task { co_return x; };

  auto [x] = coro::sync_wait(coro::when_all(make_void_task()));
  (void)x;
  EXPECT_EQ(void_task_count, 1);

  auto [a, b] =
      coro::sync_wait(coro::when_all(make_void_task(), make_void_task()));
  (void)a;
  (void)b;
  EXPECT_EQ(void_task_count, 3);

  auto [v1, i, v2] = coro::sync_wait(
      coro::when_all(make_void_task(), make_int_task(123), make_void_task()));
  (void)v1;
  (void)v2;
  EXPECT_EQ(void_task_count, 5);
  EXPECT_EQ(i, 123);
}

TEST(WhenAllTest, IfAnyTaskThrows) {
  struct X {};
  struct Y {};

  int started_count = 0;
  auto make_task = [&](int value) -> coro::task<int> {
    ++started_count;
    if (value == 0) {
      throw X{};
    }
    if (value == 1) {
      throw Y{};
    }
    co_return value;
  };

  coro::sync_wait([&]() -> coro::task<> {
    try {
      (void)co_await coro::when_all(make_task(0), make_task(1), make_task(2));
    } catch (const X&) {
    } catch (const Y&) {
    }
  }());
}

}  // namespace
