#include <gtest/gtest.h>

#include <array>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

#include "coro/coro.h"
#include "coro/type_traits.h"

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
class MutexContractTest : public testing::Test {};

using MutexFlavors = testing::Types<TaskFlavor, NothrowTaskFlavor>;
TYPED_TEST_SUITE(MutexContractTest, MutexFlavors);

static_assert(coro::awaitable<decltype(std::declval<coro::mutex&>().lock())>);
static_assert(
    coro::awaitable<decltype(std::declval<coro::mutex&>().scoped_lock())>);
static_assert(
    std::is_same_v<
        coro::awaiter_result_t<decltype(std::declval<coro::mutex&>().lock())>,
        void>);
static_assert(
    std::is_same_v<coro::awaiter_result_t<
                       decltype(std::declval<coro::mutex&>().scoped_lock())>,
                   coro::lock_guard>);
static_assert(!std::is_copy_constructible_v<coro::lock_guard>);
static_assert(!std::is_copy_assignable_v<coro::lock_guard>);

TEST(MutexTest, TryLockBasicStateTransitions) {
  coro::mutex mutex;

  EXPECT_TRUE(mutex.try_lock());
  EXPECT_FALSE(mutex.try_lock());

  mutex.unlock();

  EXPECT_TRUE(mutex.try_lock());
  mutex.unlock();
}

TYPED_TEST(MutexContractTest, LockAcquiresAndUnlocksManually) {
  using void_task = TypeParam::template task_t<>;

  coro::mutex mutex;
  bool acquired = false;

  coro::sync_wait([&]() -> void_task {
    co_await mutex.lock();
    acquired = true;

    EXPECT_FALSE(mutex.try_lock());

    mutex.unlock();

    EXPECT_TRUE(mutex.try_lock());
    coro::lock_guard guard(mutex, std::adopt_lock);
    co_return;
  }());

  EXPECT_TRUE(acquired);
}

TYPED_TEST(MutexContractTest, ScopedLockReleasesOnScopeExit) {
  using void_task = TypeParam::template task_t<>;

  coro::mutex mutex;
  bool released = false;

  coro::sync_wait([&]() -> void_task {
    {
      [[maybe_unused]] const auto lock = co_await mutex.scoped_lock();
      EXPECT_FALSE(mutex.try_lock());
    }

    released = true;
    EXPECT_TRUE(mutex.try_lock());
    coro::lock_guard guard(mutex, std::adopt_lock);
    co_return;
  }());

  EXPECT_TRUE(released);
}

TYPED_TEST(MutexContractTest, QueuedWaitersResumeInOrder) {
  using void_task = TypeParam::template task_t<>;

  coro::mutex mutex;
  ASSERT_TRUE(mutex.try_lock());

  int active_count = 0;
  int peak_active_count = 0;
  std::vector<int> acquisition_order;
  coro::async_manual_reset_event a;
  coro::async_manual_reset_event b;
  coro::async_manual_reset_event c;

  auto create_waiter = [&](const int id,
                           coro::async_manual_reset_event& event) -> void_task {
    [[maybe_unused]] const auto lock = co_await mutex.scoped_lock();
    ++active_count;
    if (active_count > peak_active_count) {
      peak_active_count = active_count;
    }
    acquisition_order.push_back(id);
    co_await event;
    --active_count;
    co_return;
  };

  auto check = [&]() -> void_task {
    EXPECT_TRUE(acquisition_order.empty());
    EXPECT_EQ(active_count, 0);

    mutex.unlock();

    EXPECT_EQ(acquisition_order.size(), 1u);
    if (acquisition_order.size() != 1u) {
      co_return;
    }
    EXPECT_EQ(acquisition_order[0], 1);
    EXPECT_EQ(active_count, 1);

    a.set();

    EXPECT_EQ(acquisition_order.size(), 2u);
    if (acquisition_order.size() != 2u) {
      co_return;
    }
    EXPECT_EQ(acquisition_order[1], 2);
    EXPECT_EQ(active_count, 1);

    b.set();

    EXPECT_EQ(acquisition_order.size(), 3u);
    if (acquisition_order.size() != 3u) {
      co_return;
    }
    EXPECT_EQ(acquisition_order[2], 3);
    EXPECT_EQ(active_count, 1);

    c.set();
    co_return;
  };

  coro::sync_wait(coro::when_all_ready(create_waiter(1, a), create_waiter(2, b),
                                       create_waiter(3, c), check()));

  EXPECT_EQ((std::vector<int>{1, 2, 3}), acquisition_order);
  EXPECT_EQ(active_count, 0);
  EXPECT_EQ(peak_active_count, 1);
}

TYPED_TEST(MutexContractTest, QueuedWaitersHandleLateArrivalAfterCachePrimed) {
  using void_task = TypeParam::template task_t<>;

  coro::mutex mutex;
  ASSERT_TRUE(mutex.try_lock());

  int active_count = 0;
  int peak_active_count = 0;
  std::vector<int> acquisition_order;
  std::vector<int> completion_order;
  coro::async_manual_reset_event a;
  coro::async_manual_reset_event b;
  coro::async_manual_reset_event c;
  coro::async_manual_reset_event d;

  auto create_waiter = [&](const int id,
                           coro::async_manual_reset_event& event) -> void_task {
    [[maybe_unused]] const auto lock = co_await mutex.scoped_lock();
    ++active_count;
    if (active_count > peak_active_count) {
      peak_active_count = active_count;
    }
    acquisition_order.push_back(id);
    co_await event;
    completion_order.push_back(id);
    --active_count;
    co_return;
  };

  auto check = [&]() -> void_task {
    EXPECT_TRUE(acquisition_order.empty());
    EXPECT_TRUE(completion_order.empty());
    EXPECT_EQ(active_count, 0);

    mutex.unlock();

    EXPECT_EQ((std::vector{1}), acquisition_order);
    EXPECT_TRUE(completion_order.empty());
    EXPECT_EQ(active_count, 1);

    a.set();

    EXPECT_EQ((std::vector{1, 2}), acquisition_order);
    EXPECT_EQ((std::vector{1}), completion_order);
    EXPECT_EQ(active_count, 1);

    auto release_remaining = [&]() -> void_task {
      EXPECT_EQ((std::vector{1, 2}), acquisition_order);
      EXPECT_EQ((std::vector{1}), completion_order);
      EXPECT_EQ(active_count, 1);

      b.set();

      EXPECT_EQ((std::vector{1, 2, 3}), acquisition_order);
      EXPECT_EQ((std::vector{1, 2}), completion_order);
      EXPECT_EQ(active_count, 1);

      c.set();

      EXPECT_EQ((std::vector{1, 2, 3, 4}), acquisition_order);
      EXPECT_EQ((std::vector{1, 2, 3}), completion_order);
      EXPECT_EQ(active_count, 1);

      d.set();
      co_return;
    };

    (void)co_await coro::when_all_ready(create_waiter(4, d),
                                        release_remaining());
    co_return;
  };

  coro::sync_wait(coro::when_all_ready(create_waiter(1, a), create_waiter(2, b),
                                       create_waiter(3, c), check()));

  EXPECT_EQ((std::vector{1, 2, 3, 4}), acquisition_order);
  EXPECT_EQ((std::vector{1, 2, 3, 4}), completion_order);
  EXPECT_EQ(active_count, 0);
  EXPECT_EQ(peak_active_count, 1);
}


TYPED_TEST(MutexContractTest, ImmediateUnlocksDrainWaitersInOrder) {
  using void_task = TypeParam::template task_t<>;

  coro::mutex mutex;
  ASSERT_TRUE(mutex.try_lock());
  const auto caller = std::this_thread::get_id();
  int next = 0;
  auto create_waiter = [&](int id) -> void_task {
    [[maybe_unused]] const auto lock = co_await mutex.scoped_lock();
    EXPECT_EQ(std::this_thread::get_id(), caller);
    EXPECT_EQ(next, id);
    ++next;
  };

  std::array<void_task, 64> waiters;
  for (int i = 0; i < static_cast<int>(waiters.size()); ++i) {
    waiters[i] = create_waiter(i);
    waiters[i].get_handle().resume();
    EXPECT_FALSE(waiters[i].get_handle().done());
  }

  mutex.unlock();

  EXPECT_EQ(next, static_cast<int>(waiters.size()));
  for (auto& waiter : waiters) {
    EXPECT_TRUE(waiter.get_handle().done());
  }
  ASSERT_TRUE(mutex.try_lock());
  mutex.unlock();
}

TYPED_TEST(MutexContractTest, NestedGuardReleaseDefersWaiterOnAnotherMutex) {
  using void_task = TypeParam::template task_t<>;

  coro::mutex a;
  coro::mutex b;
  ASSERT_TRUE(a.try_lock());
  ASSERT_TRUE(b.try_lock());
  const auto caller = std::this_thread::get_id();
  std::vector<int> order;
  auto wait_on_b = [&]() -> void_task {
    [[maybe_unused]] const auto lock = co_await b.scoped_lock();
    EXPECT_EQ(std::this_thread::get_id(), caller);
    order.push_back(3);
  };
  auto release_b = [&]() -> void_task {
    [[maybe_unused]] const auto lock = co_await a.scoped_lock();
    EXPECT_EQ(std::this_thread::get_id(), caller);
    {
      coro::lock_guard guard(b, std::adopt_lock);
      order.push_back(1);
    }
    order.push_back(2);
  };
  auto b_waiter = wait_on_b();
  auto a_waiter = release_b();
  b_waiter.get_handle().resume();
  a_waiter.get_handle().resume();
  EXPECT_TRUE(order.empty());

  a.unlock();

  EXPECT_EQ((std::vector{1, 2, 3}), order);
  EXPECT_TRUE(a_waiter.get_handle().done());
  EXPECT_TRUE(b_waiter.get_handle().done());
  ASSERT_TRUE(a.try_lock());
  a.unlock();
  ASSERT_TRUE(b.try_lock());
  b.unlock();
}

}  // namespace
