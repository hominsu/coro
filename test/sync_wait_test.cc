#include <gtest/gtest.h>

#include <coroutine>
#include <string>
#include <type_traits>
#include <utility>

#include "coro/coro.h"

namespace {

struct move_only_awaitable {
  inline static int move_construction_count = 0;

  int value = 0;

  static void reset_counts() { move_construction_count = 0; }

  explicit move_only_awaitable(int v) noexcept : value(v) {}

  move_only_awaitable(const move_only_awaitable&) = delete;
  move_only_awaitable& operator=(const move_only_awaitable&) = delete;

  move_only_awaitable(move_only_awaitable&& other) noexcept
      : value(other.value) {
    ++move_construction_count;
    other.value = -1;
  }
  move_only_awaitable& operator=(move_only_awaitable&&) = delete;

  bool await_ready() const noexcept { return true; }
  void await_suspend(std::coroutine_handle<>) const noexcept {}
  int await_resume() const noexcept { return value; }
};

struct throwing_dtor_awaitable {
  int value = 0;

  explicit throwing_dtor_awaitable(int v) noexcept : value(v) {}
  ~throwing_dtor_awaitable() noexcept(false) {}

  bool await_ready() const noexcept { return true; }
  void await_suspend(std::coroutine_handle<>) const noexcept {}
  int await_resume() const noexcept { return value; }
};

struct TaskFlavor {
  template <typename T = void>
  using task_t = coro::task<T>;
};

struct NothrowTaskFlavor {
  template <typename T = void>
  using task_t = coro::nothrow_task<T>;
};

template <typename Flavor>
class SyncWaitContractTest : public testing::Test {};

using SyncWaitFlavors = testing::Types<TaskFlavor, NothrowTaskFlavor>;
TYPED_TEST_SUITE(SyncWaitContractTest, SyncWaitFlavors);

TYPED_TEST(SyncWaitContractTest, ReturnTypeCategoryMatchesValueCategory) {
  using string_task = TypeParam::template task_t<std::string>;

  static_assert(
      std::is_same_v<decltype(coro::sync_wait(std::declval<string_task>())),
                     std::string&&>);
  static_assert(
      std::is_same_v<decltype(coro::sync_wait(std::declval<string_task&>())),
                     std::string&>);
}

TYPED_TEST(SyncWaitContractTest, SyncWaitTaskOfStringLvalue) {
  using string_task = TypeParam::template task_t<std::string>;

  auto make_task = []() -> string_task { co_return "foo"; };

  auto task = make_task();
  EXPECT_EQ(coro::sync_wait(task), "foo");
}

TYPED_TEST(SyncWaitContractTest, SyncWaitTaskOfStringRvalue) {
  using string_task = TypeParam::template task_t<std::string>;

  auto make_task = []() -> string_task { co_return "foo"; };

  EXPECT_EQ(coro::sync_wait(make_task()), "foo");
}

TYPED_TEST(SyncWaitContractTest, SyncWaitWithLvalueAwaitableDoesNotTakeOwnership) {
  move_only_awaitable::reset_counts();

  move_only_awaitable awaitable{7};

  EXPECT_EQ(coro::sync_wait(awaitable), 7);
  EXPECT_EQ(move_only_awaitable::move_construction_count, 0);
  EXPECT_EQ(awaitable.value, 7);
}

TYPED_TEST(SyncWaitContractTest, SyncWaitWithLvalueAwaitableSupportsThrowingDtor) {
  throwing_dtor_awaitable awaitable{11};
  EXPECT_EQ(coro::sync_wait(awaitable), 11);
}

TYPED_TEST(SyncWaitContractTest, MakeSyncWaitTaskWithRvalueAwaitableTakesOwnership) {
  move_only_awaitable::reset_counts();

  auto task = coro::make_sync_wait_task(move_only_awaitable{9});
  coro::sync_manual_reset_event event;
  task.start(event);
  event.wait();

  EXPECT_EQ(std::move(task).result(), 9);
  EXPECT_GE(move_only_awaitable::move_construction_count, 1);
}

}  // namespace
