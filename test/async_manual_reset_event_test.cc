#include <gtest/gtest.h>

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
class AsyncManualResetEventContractTest : public testing::Test {};

using AsyncManualResetEventFlavors =
    testing::Types<TaskFlavor, NothrowTaskFlavor>;
TYPED_TEST_SUITE(AsyncManualResetEventContractTest,
                 AsyncManualResetEventFlavors);

TEST(AsyncManualResetEventTest, InitiallyNotSet) {
  const coro::async_manual_reset_event event;
  EXPECT_FALSE(event.is_set());
}

TEST(AsyncManualResetEventTest, InitiallySet) {
  const coro::async_manual_reset_event event{true};
  EXPECT_TRUE(event.is_set());
}

TEST(AsyncManualResetEventTest, SetAndReset) {
  coro::async_manual_reset_event event;
  EXPECT_FALSE(event.is_set());
  event.set();
  EXPECT_TRUE(event.is_set());
  event.set();
  EXPECT_TRUE(event.is_set());
  event.reset();
  EXPECT_FALSE(event.is_set());
  event.reset();
  EXPECT_FALSE(event.is_set());
  event.set();
  EXPECT_TRUE(event.is_set());
}

TYPED_TEST(AsyncManualResetEventContractTest, AwaitNotSetEvent) {
  using void_task = TypeParam::template task_t<>;

  coro::async_manual_reset_event event;

  auto create_waiter = [&](bool& flag) -> void_task {
    co_await event;
    flag = true;
  };

  bool completed1 = false;
  bool completed2 = false;

  auto check = [&]() -> void_task {
    EXPECT_FALSE(completed1);
    EXPECT_FALSE(completed2);

    event.reset();

    EXPECT_FALSE(completed1);
    EXPECT_FALSE(completed2);

    event.set();

    EXPECT_TRUE(completed1);
    EXPECT_TRUE(completed2);

    co_return;
  };

  coro::sync_wait(coro::when_all_ready(create_waiter(completed1),
                                       create_waiter(completed2), check()));
}

TYPED_TEST(AsyncManualResetEventContractTest,
           AwaitAlreadySetEventDoesNotSuspend) {
  using void_task = TypeParam::template task_t<>;

  coro::async_manual_reset_event event{true};

  auto create_waiter = [&]() -> void_task { co_await event; };

  coro::sync_wait(coro::when_all_ready(create_waiter(), create_waiter()));
}

}  // namespace
