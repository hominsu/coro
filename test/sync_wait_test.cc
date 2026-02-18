#include <gtest/gtest.h>

#include <string>
#include <type_traits>
#include <utility>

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

TYPED_TEST(SyncWaitContractTest, SyncWaitTaskOfString) {
  using string_task = TypeParam::template task_t<std::string>;

  auto make_task = []() -> string_task { co_return "foo"; };

  auto task = make_task();
  EXPECT_EQ(coro::sync_wait(task), "foo");
  EXPECT_EQ(coro::sync_wait(make_task()), "foo");
}

}  // namespace
