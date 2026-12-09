#include <gtest/gtest.h>

#include <coroutine>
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
                     std::string>);
  static_assert(
      std::is_same_v<decltype(coro::sync_wait(std::declval<string_task&>())),
                     std::string&>);
  static_assert(std::is_same_v<decltype(coro::nothrow_sync_wait(
                                   std::declval<string_task>())),
                               std::string>);
  static_assert(std::is_same_v<decltype(coro::nothrow_sync_wait(
                                   std::declval<string_task&>())),
                               std::string&>);
}

TYPED_TEST(SyncWaitContractTest, SyncWaitTaskOfString) {
  using string_task = TypeParam::template task_t<std::string>;

  auto make_task = []() -> string_task { co_return "foo"; };

  auto task = make_task();
  EXPECT_EQ(coro::sync_wait(task), "foo");
  EXPECT_EQ(coro::sync_wait(make_task()), "foo");
}

struct holder {
  struct awaiter {
    std::string s{"0123456789abcdefghijklmnopqrstuvwxyz"};
    bool await_ready() const noexcept { return true; }
    void await_suspend(std::coroutine_handle<>) const noexcept {}
    std::string&& await_resume() noexcept { return std::move(s); }
  };

  awaiter operator co_await() const noexcept { return {}; }
};

TEST(SyncWaitTest, RvalueMemberAwaiterDoesNotDangle) {
  static_assert(
      std::is_same_v<decltype(coro::sync_wait(std::declval<holder>())),
                     std::string>);
  static_assert(
      std::is_same_v<decltype(coro::nothrow_sync_wait(std::declval<holder>())),
                     std::string>);

  constexpr char kText[] = "0123456789abcdefghijklmnopqrstuvwxyz";

  std::string from_sync = coro::sync_wait(holder{});
  EXPECT_EQ(from_sync, kText);

  std::string from_nothrow = coro::nothrow_sync_wait(holder{});
  EXPECT_EQ(from_nothrow, kText);
}

struct ExplicitReady {
  explicit operator bool() const noexcept { return true; }
};

struct ConversionAwaiter {
  ExplicitReady await_ready() & noexcept { return {}; }
  void await_suspend(std::coroutine_handle<>) & noexcept {}
  int await_resume() & noexcept { return 42; }
};

struct MemberConversion {
  ConversionAwaiter operator co_await() && noexcept { return {}; }
};

struct AdlConversion {
  friend ConversionAwaiter operator co_await(AdlConversion&&) noexcept {
    return {};
  }
};

struct InvalidMemberConversion : ConversionAwaiter {
  int operator co_await() const noexcept { return 0; }
};

struct InvalidAdlConversion : ConversionAwaiter {
  friend int operator co_await(InvalidAdlConversion&&) noexcept {
    return 0;
  }
};

struct NonDestructibleAwaiter : ConversionAwaiter {
  ~NonDestructibleAwaiter() = delete;
};

struct NonDestructibleConversion : ConversionAwaiter {
  NonDestructibleAwaiter operator co_await() const noexcept;
};

static_assert(coro::awaitable<MemberConversion>);
static_assert(coro::awaitable<AdlConversion>);
static_assert(!coro::awaitable<MemberConversion&>);
static_assert(!coro::awaitable<AdlConversion&>);
static_assert(!coro::awaitable<InvalidMemberConversion>);
static_assert(!coro::awaitable<InvalidAdlConversion>);
static_assert(!coro::awaitable<NonDestructibleConversion>);

TEST(SyncWaitTest, AcceptsAwaiterReturnedByCoAwaitOperator) {
  EXPECT_EQ(coro::sync_wait(MemberConversion{}), 42);
  EXPECT_EQ(coro::sync_wait(AdlConversion{}), 42);
}

}  // namespace
