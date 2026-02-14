#include <gtest/gtest.h>

#include <concepts>
#include <coroutine>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <utility>

#include "coro/coro.h"

namespace compile_time_checks {

struct not_awaitable {};

struct rvalue_result_awaiter {
  int value{0};

  bool await_ready() const noexcept { return true; }
  void await_suspend(std::coroutine_handle<>) const noexcept {}
  int&& await_resume() noexcept { return std::move(value); }
};

template <typename T>
concept can_sync_wait =
    requires(T&& value) { coro::sync_wait(std::forward<T>(value)); };

template <typename T>
concept has_sync_wait_result =
    requires { typename coro::sync_wait_result_t<T>; };

static_assert(
    std::same_as<decltype(coro::sync_wait(std::declval<coro::task<int>&&>())),
                 int>);
static_assert(
    std::same_as<decltype(coro::sync_wait(std::declval<coro::task<int&>&&>())),
                 int&>);
static_assert(
    std::same_as<decltype(coro::sync_wait(std::declval<coro::task<void>&&>())),
                 void>);
static_assert(can_sync_wait<coro::task<int>&&>);
static_assert(!can_sync_wait<not_awaitable&&>);
static_assert(has_sync_wait_result<coro::task<int>&&>);
static_assert(!has_sync_wait_result<not_awaitable&&>);

static_assert(
    std::same_as<coro::sync_wait_result_t<rvalue_result_awaiter&&>, int>);
static_assert(
    std::same_as<coro::sync_wait_result_t<rvalue_result_awaiter&>, int&&>);

}  // namespace compile_time_checks

namespace runtime_checks {

coro::task<int> value_task(const int value) { co_return value; }

coro::task<void> void_task(bool& finished) {
  finished = true;
  co_return;
}

coro::task<int> throw_task() {
  throw std::runtime_error("boom");
  co_return 0;
}

coro::task<int&> ref_task(int& value) { co_return value; }

coro::task<std::unique_ptr<int>> ptr_task(const int value) {
  co_return std::make_unique<int>(value);
}

TEST(SyncWaitTest, ReturnsValueResult) {
  EXPECT_EQ(coro::sync_wait(value_task(7)), 7);
}

TEST(SyncWaitTest, WaitsVoidResult) {
  bool finished = false;
  coro::sync_wait(void_task(finished));
  EXPECT_TRUE(finished);
}

TEST(SyncWaitTest, RethrowsException) {
  EXPECT_THROW((void)coro::sync_wait(throw_task()), std::runtime_error);
}

TEST(SyncWaitTest, ReferenceResultIsCopiedOut) {
  int value = 11;
  const auto copied = coro::sync_wait(ref_task(value));
  value = 42;

  EXPECT_EQ(copied, 11);
}

TEST(SyncWaitTest, SupportsMoveOnlyResult) {
  auto ptr = coro::sync_wait(ptr_task(9));

  ASSERT_NE(ptr, nullptr);
  EXPECT_EQ(*ptr, 9);
}

}  // namespace runtime_checks
