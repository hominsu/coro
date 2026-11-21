#include <gtest/gtest.h>

#include <coroutine>
#include <exception>
#include <tuple>

#include "coro/coro.h"

namespace {

// Distinct from other exceptions so the test checks that this failure, and
// not some unrelated runtime_error, is what propagates.
struct move_failure : std::exception {};

// co_yield materializes the prvalue from await_resume without a move, so the
// first move is the one inside yield_value that constructs the stored result.
int g_moves = 0;

struct throw_on_move {
  int value = 0;

  explicit throw_on_move(int v) : value(v) {}

  throw_on_move(throw_on_move&& other) : value(other.value) {
    if (++g_moves == 1) {
      throw move_failure{};
    }
  }

  throw_on_move(const throw_on_move&) = delete;
};

struct ready_awaitable {
  bool await_ready() noexcept { return true; }
  void await_suspend(std::coroutine_handle<>) noexcept {}
  throw_on_move await_resume() { return throw_on_move{7}; }
};

TEST(YieldValueExceptionTest, SyncWaitPropagatesThrowFromResultConstruction) {
  g_moves = 0;
  EXPECT_THROW(static_cast<void>(coro::sync_wait(ready_awaitable{})),
               move_failure);
}

TEST(YieldValueExceptionTest, WhenAllPropagatesThrowFromResultConstruction) {
  g_moves = 0;
  auto ready = coro::when_all_ready(ready_awaitable{});
  auto& tasks = coro::sync_wait(ready);
  EXPECT_THROW(static_cast<void>(std::get<0>(tasks).result()), move_failure);

  g_moves = 0;
  EXPECT_THROW(
      static_cast<void>(coro::sync_wait(coro::when_all(ready_awaitable{}))),
      move_failure);
}

}  // namespace
