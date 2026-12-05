#include "coro/utils/get_awaiter.h"

#include <gtest/gtest.h>

#include <concepts>
#include <coroutine>
#include <type_traits>
#include <utility>

#include "coro/coro.h"

namespace {

struct CountingAwaiter {
  int* resume_count = nullptr;

  bool await_ready() noexcept { return true; }
  void await_suspend(std::coroutine_handle<>) noexcept {}
  int await_resume() noexcept {
    ++*resume_count;
    return 42;
  }
};

struct MemberAwaitable {
  int* member_count = nullptr;

  CountingAwaiter operator co_await() noexcept { return {member_count}; }
};

struct FreeAwaitable {
  int* free_count = nullptr;
};

CountingAwaiter operator co_await(FreeAwaitable value) noexcept {
  return {value.free_count};
}

struct DualAwaitable {
  int* member_count = nullptr;
  int* free_count = nullptr;

  CountingAwaiter operator co_await() noexcept { return {member_count}; }
};

CountingAwaiter operator co_await(DualAwaitable value) noexcept {
  return {value.free_count};
}

struct RefQualifiedAwaitable {
  bool lvalue_used = false;
  bool rvalue_used = false;

  struct awaiter {
    int await_ready() noexcept { return true; }
    void await_suspend(std::coroutine_handle<>) noexcept {}
    bool* flag = nullptr;
    int await_resume() noexcept {
      *flag = true;
      return 7;
    }
  };

  awaiter operator co_await() & noexcept { return {.flag = &lvalue_used}; }
  awaiter operator co_await() && noexcept { return {.flag = &rvalue_used}; }
};

struct NotAwaitable {};

struct MinimalAwaiter {
  bool await_ready() noexcept { return true; }
  void await_suspend(std::coroutine_handle<>) noexcept {}
  int await_resume() noexcept { return 3; }
};

struct ExplicitBool {
  explicit operator bool() const noexcept { return true; }
};

struct ExplicitReadyAwaiter : MinimalAwaiter {
  ExplicitBool await_ready() const noexcept { return {}; }
};

struct NotCondition {
  bool operator!() const noexcept { return false; }
};

struct InvalidReadyAwaiter : MinimalAwaiter {
  NotCondition await_ready() const noexcept { return {}; }
};

template <typename Result>
struct SuspendResultAwaiter : MinimalAwaiter {
  Result await_suspend(std::coroutine_handle<>) noexcept;
};

struct TestPromise;

template <typename T>
concept can_get_awaiter =
    requires(T&& value) { coro::utils::get_awaiter(std::forward<T>(value)); };

static_assert(can_get_awaiter<MemberAwaitable>);
static_assert(can_get_awaiter<FreeAwaitable>);
static_assert(can_get_awaiter<MinimalAwaiter&>);
static_assert(!can_get_awaiter<NotAwaitable>);
static_assert(can_get_awaiter<ExplicitReadyAwaiter>);
static_assert(!can_get_awaiter<InvalidReadyAwaiter>);
static_assert(can_get_awaiter<SuspendResultAwaiter<void>>);
static_assert(can_get_awaiter<SuspendResultAwaiter<bool>>);
static_assert(can_get_awaiter<SuspendResultAwaiter<std::coroutine_handle<>>>);
static_assert(
    can_get_awaiter<SuspendResultAwaiter<std::coroutine_handle<TestPromise>>>);
static_assert(!can_get_awaiter<SuspendResultAwaiter<int>>);
static_assert(!can_get_awaiter<SuspendResultAwaiter<bool&>>);
static_assert(!can_get_awaiter<SuspendResultAwaiter<std::coroutine_handle<>&>>);

static_assert(std::is_same_v<decltype(coro::utils::get_awaiter(
                                 std::declval<MinimalAwaiter&>())),
                             MinimalAwaiter&>);
static_assert(std::is_same_v<decltype(coro::utils::get_awaiter(
                                 std::declval<MinimalAwaiter&&>())),
                             MinimalAwaiter&&>);

TEST(GetAwaiterTest, UsesMemberOperatorCoAwaitWhenAvailable) {
  int member_resumed = 0;
  int free_resumed = 0;

  auto run = [&]() -> coro::task<int> {
    co_return co_await coro::utils::get_awaiter(DualAwaitable{
        .member_count = &member_resumed, .free_count = &free_resumed});
  };

  EXPECT_EQ(coro::sync_wait(run()), 42);
  EXPECT_EQ(member_resumed, 1);
  EXPECT_EQ(free_resumed, 0);
}

TEST(GetAwaiterTest, UsesFreeOperatorCoAwaitWhenNoMemberExists) {
  int free_resumed = 0;

  auto run = [&]() -> coro::task<int> {
    co_return co_await coro::utils::get_awaiter(
        FreeAwaitable{.free_count = &free_resumed});
  };

  EXPECT_EQ(coro::sync_wait(run()), 42);
  EXPECT_EQ(free_resumed, 1);
}

TEST(GetAwaiterTest, PreservesValueCategoryForMemberOperatorCoAwait) {
  RefQualifiedAwaitable awaitable;

  auto lvalue_run = [&]() -> coro::task<int> {
    co_return co_await coro::utils::get_awaiter(awaitable);
  };
  auto rvalue_run = [&]() -> coro::task<int> {
    co_return co_await coro::utils::get_awaiter(std::move(awaitable));
  };

  EXPECT_EQ(coro::sync_wait(lvalue_run()), 7);
  EXPECT_TRUE(awaitable.lvalue_used);
  EXPECT_FALSE(awaitable.rvalue_used);

  EXPECT_EQ(coro::sync_wait(rvalue_run()), 7);
  EXPECT_TRUE(awaitable.rvalue_used);
}

TEST(GetAwaiterTest, SyncWaitAcceptsExplicitBoolAwaitReady) {
  EXPECT_EQ(coro::sync_wait(ExplicitReadyAwaiter{}), 3);
}

TEST(GetAwaiterTest, ReturnsExistingAwaiterObject) {
  MinimalAwaiter awaiter;
  auto&& result = coro::utils::get_awaiter(awaiter);

  static_assert(std::is_same_v<decltype(result), MinimalAwaiter&>);
  EXPECT_EQ(&result, &awaiter);

  auto run = [&]() -> coro::task<int> { co_return co_await result; };
  EXPECT_EQ(coro::sync_wait(run()), 3);
}

}  // namespace
