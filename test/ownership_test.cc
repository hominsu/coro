#include <gtest/gtest.h>

#include <memory>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include "coro/coro.h"
#include "coro/utils/awaitable_holder.h"
#include "coro/utils/indestructible.h"
#include "coro/utils/scoped_guard.h"

namespace {

template <typename T>
constexpr bool noncopyable = !std::is_copy_constructible_v<T> &&
                             !std::is_copy_assignable_v<T>;
template <typename T>
constexpr bool immovable = noncopyable<T> &&
                           !std::is_move_constructible_v<T> &&
                           !std::is_move_assignable_v<T>;
template <typename T>
constexpr bool unique_owner = noncopyable<T> &&
                              std::is_nothrow_move_constructible_v<T> &&
                              std::is_nothrow_move_assignable_v<T>;
template <typename T>
constexpr bool shared_owner = std::is_nothrow_copy_constructible_v<T> &&
                              std::is_nothrow_copy_assignable_v<T> &&
                              std::is_nothrow_move_constructible_v<T> &&
                              std::is_nothrow_move_assignable_v<T>;

// These assertions also catch accidental fallback from move to copying.
static_assert(unique_owner<coro::task<>>);
static_assert(unique_owner<coro::task<int>>);
static_assert(unique_owner<coro::task<int&>>);
static_assert(unique_owner<coro::nothrow_task<>>);
static_assert(unique_owner<coro::nothrow_task<int>>);
static_assert(unique_owner<coro::nothrow_task<int&>>);
static_assert(unique_owner<coro::when_all_task<int>>);
static_assert(unique_owner<coro::nothrow_when_all_task<int>>);
static_assert(unique_owner<coro::sync_wait_task<int>>);
static_assert(unique_owner<coro::nothrow_sync_wait_task<int>>);
static_assert(unique_owner<coro::utils::coro_holder<coro::task<>::promise_type>>);
static_assert(unique_owner<coro::utils::awaitable_holder<coro::task<>>>);
static_assert(noncopyable<coro::utils::awaitable_holder<int&>>);
static_assert(shared_owner<coro::shared_task<>>);
static_assert(shared_owner<coro::shared_task<int>>);
static_assert(shared_owner<coro::shared_task<int&>>);
static_assert(shared_owner<coro::nothrow_shared_task<>>);
static_assert(shared_owner<coro::nothrow_shared_task<int>>);
static_assert(shared_owner<coro::nothrow_shared_task<int&>>);
static_assert(immovable<coro::task<>::promise_type>);
static_assert(immovable<coro::nothrow_task<>::promise_type>);
static_assert(immovable<coro::async_manual_reset_event>);
static_assert(immovable<coro::sync_manual_reset_event>);
static_assert(immovable<coro::mutex>);
static_assert(immovable<coro::lock_guard>);
static_assert(immovable<coro::utils::latch>);
static_assert(immovable<coro::utils::indestructible<int>>);
using Guard = coro::utils::scope_guard<decltype([]() noexcept {})>;
static_assert(immovable<Guard>);

using TupleAll = coro::when_all_ready_awaitable<std::tuple<coro::when_all_task<>>>;
using VectorAll = coro::when_all_ready_awaitable<std::vector<coro::when_all_task<>>>;
static_assert(noncopyable<TupleAll> && std::is_nothrow_move_constructible_v<TupleAll>);
static_assert(noncopyable<VectorAll> && std::is_nothrow_move_constructible_v<VectorAll>);
static_assert(!std::is_move_assignable_v<TupleAll>);
static_assert(!std::is_move_assignable_v<VectorAll>);

TEST(OwnershipTest, ScopeGuardCleansUpOnlyOnce) {
  int calls = 0;
  {
    coro::utils::scope_guard guard([&]() noexcept { ++calls; });
    guard.reset();
    guard.reset();
    EXPECT_EQ(calls, 1);
  }
  EXPECT_EQ(calls, 1);
  {
    coro::utils::scope_guard guard([&]() noexcept { ++calls; });
    guard.release();
    guard.reset();
  }
  EXPECT_EQ(calls, 1);
  {
    coro::utils::scope_guard guard([&]() noexcept { ++calls; });
  }
  EXPECT_EQ(calls, 2);
}

TEST(OwnershipTest, LockGuardReleasesExactlyAtScopeExit) {
  coro::mutex mutex;
  ASSERT_TRUE(mutex.try_lock());
  {
    coro::lock_guard guard(mutex, std::adopt_lock);
    EXPECT_FALSE(mutex.try_lock());
  }
  ASSERT_TRUE(mutex.try_lock());
  mutex.unlock();
}

template <typename T>
class SharedOwnershipTest : public testing::Test {};
using SharedTasks = testing::Types<coro::shared_task<int>,
                                   coro::nothrow_shared_task<int>>;
TYPED_TEST_SUITE(SharedOwnershipTest, SharedTasks);

TYPED_TEST(SharedOwnershipTest, CopiesShareFrameAndLastOwnerReleasesIt) {
  using task = TypeParam;
  auto make = [](std::shared_ptr<int> token) -> task { co_return *token; };
  auto token = std::make_shared<int>(42);
  std::weak_ptr<int> lifetime = token;
  auto original = make(std::move(token));
  auto copy = original;
  task assigned;
  assigned = original;
  EXPECT_EQ(&coro::sync_wait(original), &coro::sync_wait(copy));
  EXPECT_EQ(&coro::sync_wait(original), &coro::sync_wait(assigned));
  auto moved = std::move(copy);
  EXPECT_EQ(copy, task{});
  task target;
  target = std::move(assigned);
  EXPECT_EQ(assigned, task{});
  auto& alias = target;
  target = alias;
  target = std::move(alias);
  EXPECT_EQ(coro::sync_wait(target), 42);
  original = task{};
  moved = task{};
  EXPECT_FALSE(lifetime.expired());
  target = task{};
  EXPECT_TRUE(lifetime.expired());
}

TYPED_TEST(SharedOwnershipTest, WhenAllCopiesLvalueAndKeepsFrameAlive) {
  using task = TypeParam;
  auto make = [](std::shared_ptr<int> token) -> task { co_return *token; };
  auto token = std::make_shared<int>(42);
  std::weak_ptr<int> lifetime = token;
  auto original = make(std::move(token));
  {
    auto all = coro::when_all_ready(original);
    original = task{};
    EXPECT_FALSE(lifetime.expired());
    EXPECT_EQ(std::get<0>(coro::sync_wait(all)).result(), 42);
  }
  EXPECT_TRUE(lifetime.expired());
}

}  // namespace
